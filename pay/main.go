package main

import (
	"context"
	"crypto/sha256"
	"database/sql"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	mysql "github.com/go-sql-driver/mysql"
	"github.com/wechatpay-apiv3/wechatpay-go/core"
	"github.com/wechatpay-apiv3/wechatpay-go/core/auth/verifiers"
	"github.com/wechatpay-apiv3/wechatpay-go/core/notify"
	"github.com/wechatpay-apiv3/wechatpay-go/core/option"
	"github.com/wechatpay-apiv3/wechatpay-go/services/payments"
	"github.com/wechatpay-apiv3/wechatpay-go/services/payments/jsapi"
	"github.com/wechatpay-apiv3/wechatpay-go/utils"
	"log"
	"net/http"
	"os"
	"regexp"
	"strings"
	"time"
)

var db *sql.DB
var svc jsapi.JsapiApiService
var notices *notify.Handler
var app, mch, notifyURL string

func ptr[T any](v *T) (z T) {
	if v != nil {
		return *v
	}
	return
}
func must[T any](v T, e error) T {
	if e != nil {
		log.Fatal(e)
	}
	return v
}
func env(k string) string {
	s := os.Getenv(k)
	if s == "" {
		log.Fatal("missing " + k)
	}
	return s
}
func fail(w http.ResponseWriter, code int, msg string) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(code)
	json.NewEncoder(w).Encode(map[string]string{"error": msg})
}

type order struct {
	id, who, no, state, wxid string
	cents                    int64
	expires                  int64
	attempted                bool
}

const fields = "id,customer,trade_no,state,COALESCE(wx_tx,''),cents,UNIX_TIMESTAMP(created)+900,pay_started"

func read(r *sql.Row) (o order, e error) {
	e = r.Scan(&o.id, &o.who, &o.no, &o.state, &o.wxid, &o.cents, &o.expires, &o.attempted)
	return
}
func matches(o order, t *payments.Transaction) bool {
	return t != nil && t.Amount != nil && t.Payer != nil && ptr(t.TradeState) == "SUCCESS" && ptr(t.Appid) == app && ptr(t.Mchid) == mch && ptr(t.OutTradeNo) == o.no && ptr(t.TransactionId) != "" && ptr(t.Amount.Currency) == "CNY" && ptr(t.Amount.Total) == o.cents && ptr(t.Payer.Openid) == o.who
}
func settle(ctx context.Context, t *payments.Transaction) error {
	if t == nil {
		return errors.New("empty transaction")
	}
	tx, e := db.BeginTx(ctx, nil)
	if e != nil {
		return e
	}
	defer tx.Rollback()
	o, e := read(tx.QueryRowContext(ctx, "SELECT "+fields+" FROM orders WHERE trade_no=? FOR UPDATE", ptr(t.OutTradeNo)))
	if e != nil {
		return e
	}
	if !matches(o, t) {
		return errors.New("payment mismatch")
	}
	if o.wxid == ptr(t.TransactionId) {
		return nil
	}
	if o.state != "unpaid" || o.wxid != "" {
		return errors.New("state conflict")
	}
	if _, e = tx.ExecContext(ctx, "UPDATE orders SET wx_tx=?,paid=cents,state='pending' WHERE id=?", ptr(t.TransactionId), o.id); e != nil {
		return e
	}
	if _, e = tx.ExecContext(ctx, "INSERT INTO events(oid,state,reason) VALUES(?,'pending','微信支付已核实')", o.id); e != nil {
		return e
	}
	return tx.Commit()
}
func notifyWX(w http.ResponseWriter, r *http.Request) {
	t := new(payments.Transaction)
	n, e := notices.ParseNotifyRequest(r.Context(), r, t)
	if e != nil {
		fail(w, 401, "通知验证失败")
		return
	}
	if n.EventType != "TRANSACTION.SUCCESS" {
		w.WriteHeader(204)
		return
	}
	if settle(r.Context(), t) != nil {
		fail(w, 503, "交易核对失败")
		return
	}
	w.WriteHeader(204)
}
func prepay(w http.ResponseWriter, r *http.Request) {
	ctx := r.Context()
	bear := r.Header.Get("Authorization")
	t, ok := strings.CutPrefix(bear, "Bearer ")
	if !ok || len(t) != 64 {
		fail(w, 401, "请先登录")
		return
	}
	sum := sha256.Sum256([]byte(t))
	var a struct {
		ID string `json:"id"`
	}
	if json.NewDecoder(r.Body).Decode(&a) != nil || !regexp.MustCompile(`^[1-9][0-9]{0,17}$`).MatchString(a.ID) {
		fail(w, 400, "订单号无效")
		return
	}
	var who string
	e := db.QueryRowContext(ctx, "SELECT customer FROM sessions WHERE digest=? AND expires>UTC_TIMESTAMP()", hex.EncodeToString(sum[:])).Scan(&who)
	if errors.Is(e, sql.ErrNoRows) {
		fail(w, 401, "请重新登录")
		return
	}
	if e != nil {
		fail(w, 503, "暂不可支付")
		return
	}
	tx, e := db.BeginTx(ctx, nil)
	if e != nil {
		fail(w, 503, "稍后重试")
		return
	}
	defer tx.Rollback()
	o, e := read(tx.QueryRowContext(ctx, "SELECT "+fields+" FROM orders WHERE id=? AND customer=? AND trade_no IS NOT NULL FOR UPDATE", a.ID, who))
	if e != nil {
		fail(w, 404, "找不到可支付订单")
		return
	}
	if o.state != "unpaid" || time.Now().Unix()+60 >= o.expires {
		fail(w, 409, "订单已支付或支付时限已到，请刷新订单")
		return
	}
	if _, e = tx.ExecContext(ctx, "UPDATE orders SET pay_started=1 WHERE id=?", o.id); e != nil || tx.Commit() != nil {
		fail(w, 503, "稍后重试")
		return
	}
	expiry := time.Unix(o.expires, 0)
	params, _, e := svc.PrepayWithRequestPayment(ctx, jsapi.PrepayRequest{Appid: &app, Mchid: &mch, OutTradeNo: &o.no, Description: core.String("饭点 · 门店餐单"), NotifyUrl: &notifyURL, TimeExpire: &expiry, Amount: &jsapi.Amount{Total: &o.cents, Currency: core.String("CNY")}, Payer: &jsapi.Payer{Openid: &who}})
	if e != nil {
		fail(w, 502, "支付预下单未完成，请刷新后重试")
		return
	}
	json.NewEncoder(w).Encode(params)
}

// Expire only never-attempted orders or ones confirmed closed at WeChat. A timeout is not proof of nonpayment.
func release(ctx context.Context, no string, confirmed bool) error {
	tx, e := db.BeginTx(ctx, nil)
	if e != nil {
		return e
	}
	defer tx.Rollback()
	o, e := read(tx.QueryRowContext(ctx, "SELECT "+fields+" FROM orders WHERE trade_no=? FOR UPDATE", no))
	if e != nil {
		return e
	}
	if o.state != "unpaid" || o.expires > time.Now().Unix() || (o.attempted && !confirmed) {
		return nil
	}
	if _, e = tx.ExecContext(ctx, "UPDATE products p JOIN `lines` l ON l.pid=p.id SET p.stock=p.stock+l.qty WHERE l.oid=?", o.id); e != nil {
		return e
	}
	if _, e = tx.ExecContext(ctx, "UPDATE orders SET state='expired' WHERE id=?", o.id); e != nil {
		return e
	}
	if _, e = tx.ExecContext(ctx, "INSERT INTO events(oid,state) VALUES(?,'expired')", o.id); e != nil {
		return e
	}
	return tx.Commit()
}
func reconcile() {
	var after int64
	for {
		time.Sleep(20 * time.Second)
		ctx, cancel := context.WithTimeout(context.Background(), 15*time.Second)
		rows, e := db.QueryContext(ctx, "SELECT id,trade_no,pay_started,UNIX_TIMESTAMP(created)+900 FROM orders WHERE state='unpaid' AND trade_no IS NOT NULL AND id>? AND (pay_started=1 OR created<UTC_TIMESTAMP()-INTERVAL 15 MINUTE) ORDER BY id LIMIT 10", after)
		if e != nil {
			cancel()
			continue
		}
		type entry struct {
			id, exp int64
			no      string
			attempt bool
		}
		var group []entry
		for rows.Next() {
			var x entry
			if rows.Scan(&x.id, &x.no, &x.attempt, &x.exp) == nil {
				group = append(group, x)
			}
		}
		rows.Close()
		cancel()
		for _, x := range group {
			after = x.id
			func() {
				ctx, c := context.WithTimeout(context.Background(), 8*time.Second)
				defer c()
				if !x.attempt {
					release(ctx, x.no, false)
					return
				}
				t, _, e := svc.QueryOrderByOutTradeNo(ctx, jsapi.QueryOrderByOutTradeNoRequest{Mchid: &mch, OutTradeNo: &x.no})
				if e != nil {
					if time.Now().Unix() > x.exp {
						log.Print("unresolved expired payment; audit required for merchant order ", x.no)
					}
					return
				}
				switch ptr(t.TradeState) {
				case "SUCCESS":
					if settle(ctx, t) != nil {
						log.Print("payment reconciliation mismatch")
					}
				case "CLOSED":
					release(ctx, x.no, true)
				case "NOTPAY":
					if time.Now().Unix() > x.exp {
						_, e = svc.CloseOrder(ctx, jsapi.CloseOrderRequest{Mchid: &mch, OutTradeNo: &x.no})
						if e == nil {
							release(ctx, x.no, true)
						}
					}
				}
			}()
		}
		if len(group) < 10 {
			after = 0
		}
	}
}
func main() {
	app = env("WX_APPID")
	mch = env("WX_MCH_ID")
	notifyURL = env("WX_NOTIFY_URL")
	if !strings.HasPrefix(notifyURL, "https://") {
		log.Fatal("HTTPS notify URL required")
	}
	priv := must(utils.LoadPrivateKeyWithPath("/keys/merchant.pem"))
	pub := must(utils.LoadPublicKeyWithPath("/keys/wechatpay.pem"))
	kid := env("WX_PUBLIC_KEY_ID")
	c := must(core.NewClient(context.Background(), option.WithWechatPayPublicKeyAuthCipher(mch, env("WX_MCH_SERIAL"), priv, kid, pub)))
	svc = jsapi.JsapiApiService{Client: c}
	v3 := env("WX_API_V3_KEY")
	if len(v3) != 32 {
		log.Fatal("Invalid API v3 key length")
	}
	notices = notify.NewNotifyHandler(v3, verifiers.NewSHA256WithRSAPubkeyVerifier(kid, *pub))
	cfg := mysql.NewConfig()
	cfg.Net = "tcp"
	cfg.Addr = "db:3306"
	cfg.User = env("DB_USER")
	cfg.Passwd = env("DB_PASSWORD")
	cfg.DBName = env("DB_NAME")
	cfg.Timeout = 5 * time.Second
	db = must(sql.Open("mysql", cfg.FormatDSN()))
	db.SetMaxOpenConns(16)
	go reconcile()
	mux := http.NewServeMux()
	mux.HandleFunc("POST /api/pay/prepay", prepay)
	mux.HandleFunc("POST /api/pay/notify", notifyWX)
	s := &http.Server{Addr: ":8081", Handler: http.MaxBytesHandler(mux, 32768), ReadTimeout: 10 * time.Second, WriteTimeout: 15 * time.Second}
	fmt.Println("payment gateway started")
	log.Fatal(s.ListenAndServe())
}
