package main

import (
	"github.com/wechatpay-apiv3/wechatpay-go/core"
	"github.com/wechatpay-apiv3/wechatpay-go/services/payments"
	"testing"
)

func TestTransactionIdentity(t *testing.T) {
	app = "app"
	mch = "shop"
	o := order{who: "alice", no: "stable", cents: 1800}
	base := func() *payments.Transaction {
		return &payments.Transaction{Appid: &app, Mchid: &mch, OutTradeNo: &o.no, TradeState: core.String("SUCCESS"), TransactionId: core.String("official-id"), Amount: &payments.TransactionAmount{Total: &o.cents, Currency: core.String("CNY")}, Payer: &payments.TransactionPayer{Openid: &o.who}}
	}
	if !matches(o, base()) {
		t.Fatal("valid rejected")
	}
	for name, edit := range map[string]func(*payments.Transaction){"amount": func(v *payments.Transaction) { v.Amount.Total = core.Int64(1) }, "currency": func(v *payments.Transaction) { v.Amount.Currency = core.String("USD") }, "payer": func(v *payments.Transaction) { v.Payer.Openid = core.String("bob") }, "merchant": func(v *payments.Transaction) { v.Mchid = core.String("other") }, "appid": func(v *payments.Transaction) { v.Appid = core.String("other") }, "order": func(v *payments.Transaction) { v.OutTradeNo = core.String("other") }, "state": func(v *payments.Transaction) { v.TradeState = core.String("NOTPAY") }, "txid": func(v *payments.Transaction) { v.TransactionId = nil }} {
		t.Run(name, func(t *testing.T) {
			v := base()
			edit(v)
			if matches(o, v) {
				t.Fatal("mismatch accepted")
			}
		})
	}
}
