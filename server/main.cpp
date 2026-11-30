#include <drogon/drogon.h>
#include <mysql.h>
#include <curl/curl.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
#include <openssl/crypto.h>
#include <algorithm>
#include <cstdlib>
#include <map>
#include <memory>
#include <regex>
#include <sstream>
#include <vector>
#include "states.hpp"
using namespace drogon;
using J=Json::Value; using S=std::string; using Row=std::vector<S>; using Rows=std::vector<Row>;
struct Err {int code; S text;};
void need(bool b,int c,const S& s){if(!b)throw Err{c,s};}
S env(const char*k){auto v=std::getenv(k);if(!v||!*v)throw std::runtime_error(S("Missing environment: ")+k);return v;}
S hex(const unsigned char*p,size_t n){S r;const char*h="0123456789abcdef";for(size_t i=0;i<n;i++){r+=h[p[i]>>4];r+=h[p[i]&15];}return r;}
S hash(const S&s){unsigned char h[32];SHA256((const unsigned char*)s.data(),s.size(),h);return hex(h,32);}
S token(){unsigned char b[32];if(RAND_bytes(b,32)!=1)throw std::runtime_error("random");return hex(b,32);}
S dump(const J&j){Json::StreamWriterBuilder w;w["indentation"]="";return Json::writeString(w,j);}
S text(const J&j,const char*k,size_t max,bool required=true){need(j[k].isString()||(!required&&j[k].isNull()),400,"字段格式错误");auto s=j[k].asString();need(s.size()<=max&&(!required||!s.empty()),400,"字段长度错误");return s;}
S key(const J&j){auto k=text(j,"key",80);need(std::regex_match(k,std::regex("[A-Za-z0-9_-]{16,80}")),400,"请求号无效");return k;}
struct DB {
 std::unique_ptr<MYSQL,decltype(&mysql_close)> m{mysql_init(nullptr),mysql_close};
 DB(){unsigned int t=5;if(!m)throw std::runtime_error("mysql init");mysql_options(m.get(),MYSQL_OPT_CONNECT_TIMEOUT,&t);mysql_options(m.get(),MYSQL_OPT_READ_TIMEOUT,&t);mysql_options(m.get(),MYSQL_OPT_WRITE_TIMEOUT,&t);
 if(!mysql_real_connect(m.get(),env("DB_HOST").c_str(),env("DB_USER").c_str(),env("DB_PASSWORD").c_str(),env("DB_NAME").c_str(),3306,nullptr,0)||mysql_set_character_set(m.get(),"utf8mb4"))throw Err{503,"数据库暂不可用"};}
 // User strings are UTF-8 bytes encoded as hex literals: independent of SQL quoting modes.
 S q(const S&s){return "CONVERT(X'"+hex((const unsigned char*)s.data(),s.size())+"' USING utf8mb4)";}
 Rows run(const S&s){if(mysql_real_query(m.get(),s.data(),s.size()))throw Err{503,"数据库繁忙，请重试"};std::unique_ptr<MYSQL_RES,decltype(&mysql_free_result)> r(mysql_store_result(m.get()),mysql_free_result);Rows rows;if(!r){if(mysql_field_count(m.get()))throw Err{503,"读取失败"};return rows;}while(auto a=mysql_fetch_row(r.get())){Row v;for(unsigned i=0;i<mysql_num_fields(r.get());i++)v.emplace_back(a[i]?a[i]:"");rows.push_back(v);}return rows;}
};
struct Tx{DB&d;bool open=true;Tx(DB&v):d(v){d.run("START TRANSACTION");}void commit(){d.run("COMMIT");open=false;}~Tx(){if(open)try{d.run("ROLLBACK");}catch(...){}}};
size_t append(char*p,size_t a,size_t b,void*u){auto&s=*static_cast<S*>(u);if(s.size()+a*b>16384)return 0;s.append(p,a*b);return a*b;}
S identify(const S&code){need(std::getenv("WX_APPID")&&*std::getenv("WX_APPID")&&std::getenv("WX_SECRET")&&*std::getenv("WX_SECRET"),503,"当前服务仅开放菜单");need(std::regex_match(code,std::regex("[A-Za-z0-9_-]{1,128}")),400,"微信登录码无效");std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);if(!c)throw Err{503,"登录不可用"};auto esc=[&](S s){auto p=curl_easy_escape(c.get(),s.c_str(),(int)s.size());if(!p)throw Err{503,"登录不可用"};S r=p;curl_free(p);return r;};S url="https://api.weixin.qq.com/sns/jscode2session?appid="+esc(env("WX_APPID"))+"&secret="+esc(env("WX_SECRET"))+"&js_code="+esc(code)+"&grant_type=authorization_code",buf;
 curl_easy_setopt(c.get(),CURLOPT_URL,url.c_str());curl_easy_setopt(c.get(),CURLOPT_WRITEFUNCTION,append);curl_easy_setopt(c.get(),CURLOPT_WRITEDATA,&buf);curl_easy_setopt(c.get(),CURLOPT_TIMEOUT,6L);curl_easy_setopt(c.get(),CURLOPT_NOSIGNAL,1L);need(curl_easy_perform(c.get())==CURLE_OK,503,"微信登录服务暂不可用");Json::CharReaderBuilder b;J j;S e;std::istringstream in(buf);need(Json::parseFromStream(b,in,&j,&e)&&j["openid"].isString()&&!j["openid"].asString().empty(),401,"微信登录失败，请重新登录");return j["openid"].asString();}
J extrasOf(const S&s){J arr(Json::arrayValue);if(!s.empty()){Json::CharReaderBuilder b;S e;std::istringstream in(s);if(!Json::parseFromStream(b,in,&arr,&e))throw std::runtime_error("options");}return arr;}
#include "mobile_auth.hpp"
J handle(const HttpRequestPtr&r){S p=r->path();J a(Json::objectValue);if(r->method()==Post){auto ptr=r->getJsonObject();need(ptr&&ptr->isObject(),400,"需要 JSON 对象");a=*ptr;} DB d;J out(Json::objectValue);
 bool mobileStaff=false;
 if(p.starts_with("/api/mobile/")){
  if(p=="/api/mobile/menu"||p=="/api/mobile/catalog"){
   auto id=mobileIdentity(d,r);
   if(p=="/api/mobile/menu"){p="/api/menu";out["role"]=id[1];}
   else{need(id[1]=="manager",403,"仅限店长");mobileStaff=true;p=r->method()==Get?"/api/inventory":(a["action"]=="delete"?"/api/catalog-delete":"/api/catalog-edit");}
  }else return mobileAccount(d,p,a,r);
 }
 if(p=="/api/login"){auto who=identify(text(a,"code",128)),t=token();d.run("INSERT INTO sessions VALUES ("+d.q(hash(t))+","+d.q(who)+",UTC_TIMESTAMP()+INTERVAL 1 DAY)");out["token"]=t;return out;}
 if(p=="/api/spotlight"){out["dish"]=J();auto rows=d.run("SELECT p.id,p.name,p.variant,p.cents,p.photo FROM featured_dish f JOIN products p ON p.id=f.product_id WHERE f.slot=1 AND p.available=1 AND p.stock>0");if(!rows.empty()){auto v=rows[0];J x;x["id"]=std::stoi(v[0]);x["name"]=v[1];x["variant"]=v[2];x["cents"]=std::stoi(v[3]);x["photo"]=v[4];out["dish"]=x;}return out;}
 if(p=="/api/menu"){out["items"]=J(Json::arrayValue);for(auto&v:d.run("SELECT id,name,variant,cents,stock,photo,COALESCE((SELECT extras FROM sku_options WHERE pid=products.id),JSON_ARRAY()) FROM products WHERE available=1 ORDER BY id")){J j;j["id"]=std::stoi(v[0]);j["name"]=v[1];j["variant"]=v[2];j["cents"]=std::stoi(v[3]);j["stock"]=std::stoi(v[4]);j["photo"]=v[5];j["extras"]=extrasOf(v[6]);out["items"].append(j);}out["building"]=env("DELIVERY_BUILDING");return out;}
 S auth=r->getHeader("authorization");need(auth.starts_with("Bearer ")&&auth.size()<=200,401,"请先登录");S t=auth.substr(7),h=hash(t),sh=hash(env("STAFF_TOKEN"));bool staff=mobileStaff||CRYPTO_memcmp(h.data(),sh.data(),64)==0;S who;
 if(!staff){auto v=d.run("SELECT customer FROM sessions WHERE digest="+d.q(h)+" AND expires>UTC_TIMESTAMP()");need(!v.empty(),401,"登录已失效");who=v[0][0];}S owner=staff?"1=1":"customer="+d.q(who);
 if(p=="/api/feature"){need(staff,403,"仅限店员");need(a["id"].isInt()&&a["id"].asInt()>=0,400,"参数错误");int id=a["id"].asInt();Tx tx(d);if(id)need(!d.run("SELECT id FROM products WHERE available=1 AND stock>0 AND id="+std::to_string(id)+" FOR UPDATE").empty(),409,"请选择已上架且有库存的菜");d.run("UPDATE featured_dish SET product_id="+(id?std::to_string(id):S("NULL"))+" WHERE slot=1");tx.commit();return out;}
 if(p=="/api/inventory"){need(staff,403,"仅限店员");out["items"]=J(Json::arrayValue);for(auto&v:d.run("SELECT id,name,variant,stock,available,cents,EXISTS(SELECT 1 FROM featured_dish f WHERE f.product_id=products.id AND slot=1),photo,COALESCE((SELECT extras FROM sku_options WHERE pid=products.id),JSON_ARRAY()) FROM products ORDER BY id")){J j;j["id"]=std::stoi(v[0]);j["name"]=v[1];j["variant"]=v[2];j["cents"]=std::stoi(v[5]);j["featured"]=v[6]=="1";j["photo"]=v[7];j["extras"]=extrasOf(v[8]);j["label"]=v[1]+" · "+v[2];j["stock"]=std::stoi(v[3]);j["available"]=v[4]=="1";out["items"].append(j);}return out;}
 if(p=="/api/catalog-group"||p=="/api/catalog-options"){
   need(staff,403,"仅限店员");auto photo=text(a,"photo",20);need(std::regex_match(photo,std::regex("rice|chicken|salad|ramen|noodles|dumplings|pasta|burger|wrap|pizza|prawn|u[0-9a-f]{19}")),400,"配图无效");
   auto extras=a["extras"];need(extras.isArray()&&extras.size()<=12,400,"最多12种配菜");std::map<S,bool> names;J opts(Json::arrayValue);for(auto& x:extras){auto n=text(x,"name",48);need(!names.count(n)&&n.find_first_not_of(" \t\r\n")!=S::npos&&x["cents"].isInt()&&x["cents"].asInt()>=0&&x["cents"].asInt()<=100000,400,"配菜名称重复或价格无效");names[n]=true;J o;o["name"]=n;o["cents"]=x["cents"];opts.append(o);}Tx tx(d);
   auto save=[&](S id){d.run("INSERT INTO sku_options(pid,extras) VALUES("+id+","+d.q(dump(opts))+") ON DUPLICATE KEY UPDATE extras="+d.q(dump(opts)));};
   if(p=="/api/catalog-options"){need(a["id"].isInt()&&a["id"].asInt()>0,400,"参数错误");S id=std::to_string(a["id"].asInt());auto r=d.run("SELECT photo FROM products WHERE id="+id+" FOR UPDATE");need(!r.empty(),404,"菜品不存在");auto o=d.run("SELECT extras FROM sku_options WHERE pid="+id);need(a["beforePhoto"]==r[0][0]&&a["beforeExtras"]==extrasOf(o.empty()?S():o[0][0]),409,"配置已变化，请刷新");d.run("UPDATE products SET photo="+d.q(photo)+" WHERE id="+id);save(id);}
   else{auto name=text(a,"name",80);auto vs=a["variants"];need(name.find_first_not_of(" \t\r\n")!=S::npos&&vs.isArray()&&vs.size()>=1&&vs.size()<=16,400,"请填写菜名及1至16个规格");auto lock=d.run("SELECT GET_LOCK('fandian.catalog.add',3)");need(!lock.empty()&&lock[0][0]=="1",503,"稍后重试");for(auto& v:vs){auto n=text(v,"variant",60);need(n.find_first_not_of(" \t\r\n")!=S::npos&&v["stock"].isInt()&&v["stock"].asInt()>=0&&v["stock"].asInt()<=100000&&v["cents"].isInt()&&v["cents"].asInt()>=1&&v["cents"].asInt()<=100000,400,"规格、售价或库存无效");need(d.run("SELECT id FROM products WHERE name="+d.q(name)+" AND variant="+d.q(n)+" LIMIT 1").empty(),409,"同名规格已存在，未发布");d.run("INSERT INTO products(name,variant,photo,cents,stock,available) VALUES("+d.q(name)+","+d.q(n)+","+d.q(photo)+","+std::to_string(v["cents"].asInt())+","+std::to_string(v["stock"].asInt())+",1)");auto id=d.run("SELECT LAST_INSERT_ID()")[0][0];save(id);out["ids"].append(std::stoi(id));}}tx.commit();return out;
 }
 if(p=="/api/catalog-add"){
   need(staff,403,"仅限店员");auto name=text(a,"name",80),variant=text(a,"variant",60),photo=text(a,"photo",20);
   need(name.find_first_not_of(" \t\r\n")!=S::npos && variant.find_first_not_of(" \t\r\n")!=S::npos,400,"菜名和规格不能为空");
   need(std::regex_match(photo,std::regex("rice|chicken|salad|ramen|noodles|dumplings|pasta|burger|wrap|pizza|prawn")),400,"请从图库选择配图");
   need(a["cents"].isInt()&&a["cents"].asInt()>=1&&a["cents"].asInt()<=100000&&a["stock"].isInt()&&a["stock"].asInt()>=0&&a["stock"].asInt()<=100000&&a["available"].isBool(),400,"售价、库存或上架状态不正确");
   Tx tx(d); // Serialize concurrent create requests, including a retry after a lost response.
   auto lock=d.run("SELECT GET_LOCK('fandian.catalog.add',3)");need(!lock.empty()&&lock[0][0]=="1",503,"正在发布其他菜品，请重试");
   need(d.run("SELECT id FROM products WHERE name="+d.q(name)+" AND variant="+d.q(variant)+" LIMIT 1").empty(),409,"这个菜名和规格已存在，请编辑已有菜品");
   d.run("INSERT INTO products(name,variant,photo,cents,stock,available) VALUES("+d.q(name)+","+d.q(variant)+","+d.q(photo)+","+std::to_string(a["cents"].asInt())+","+std::to_string(a["stock"].asInt())+","+(a["available"].asBool()?"1":"0")+")");out["id"]=std::stoi(d.run("SELECT LAST_INSERT_ID()")[0][0]);tx.commit();return out;
 }
 if(p=="/api/catalog-delete"){
   need(staff,403,"仅限店长");need(a["id"].isInt()&&a["id"].asInt()>0&&a["expected"].isObject(),400,"缺少菜品或原始数据");
   S id=std::to_string(a["id"].asInt());Tx tx(d);
   auto v=d.run("SELECT name,variant,cents,stock,available FROM products WHERE id="+id+" FOR UPDATE");need(!v.empty(),404,"菜品已不存在，请刷新");
   J cur;cur["name"]=v[0][0];cur["variant"]=v[0][1];cur["cents"]=std::stoi(v[0][2]);cur["stock"]=std::stoi(v[0][3]);cur["available"]=v[0][4]=="1";need(cur==a["expected"],409,"菜品已变化，请刷新后重新确认");
   need(d.run("SELECT 1 FROM `lines` WHERE pid="+id+" LIMIT 1").empty(),409,"这份规格已有订单记录，不能删除。请编辑菜品并取消在顾客菜单展示。");
   d.run("UPDATE featured_dish SET product_id=NULL WHERE product_id="+id);d.run("DELETE FROM products WHERE id="+id);tx.commit();out["deletedId"]=a["id"];return out;
 }
 if(p=="/api/catalog-edit"){
   need(staff,403,"仅限店员");need(a["id"].isInt()&&a["id"].asInt()>0&&a["expected"].isObject(),400,"参数错误");
   auto name=text(a,"name",80),variant=text(a,"variant",60);need(a["cents"].isInt()&&a["cents"].asInt()>0&&a["cents"].asInt()<=100000&&a["stock"].isInt()&&a["stock"].asInt()>=0&&a["stock"].asInt()<=100000&&a["available"].isBool(),400,"价格或库存无效");
   S id=std::to_string(a["id"].asInt());Tx tx(d);auto v=d.run("SELECT name,variant,cents,stock,available FROM products WHERE id="+id+" FOR UPDATE");need(!v.empty(),404,"菜品不存在");J current;current["name"]=v[0][0];current["variant"]=v[0][1];current["cents"]=std::stoi(v[0][2]);current["stock"]=std::stoi(v[0][3]);current["available"]=v[0][4]=="1";need(current==a["expected"],409,"菜品或库存已变化，请重新加载");
   d.run("UPDATE products SET name="+d.q(name)+",variant="+d.q(variant)+",cents="+std::to_string(a["cents"].asInt())+",stock="+std::to_string(a["stock"].asInt())+",available="+(a["available"].asBool()?"1":"0")+" WHERE id="+id);tx.commit();out["ok"]=true;return out;
 }
 if(p=="/api/availability"){need(staff,403,"仅限店员");need(a["pid"].isInt()&&a["pid"].asInt()>0&&a["available"].isBool(),400,"菜品格式错误");auto pid=std::to_string(a["pid"].asInt());Tx tx(d);need(!d.run("SELECT id FROM products WHERE id="+pid+" FOR UPDATE").empty(),404,"菜品不存在");d.run("UPDATE products SET available="+S(a["available"].asBool()?"1":"0")+" WHERE id="+pid);tx.commit();return out;}
 if(p=="/api/create"){need(std::getenv("PAY_ENABLED")&&S(std::getenv("PAY_ENABLED"))=="1",503,"门店暂未开通微信收款，未创建订单");need(!staff,403,"需要顾客身份");auto k=key(a),mode=text(a,"mode",16),dest=text(a,"destination",120,false),note=text(a,"note",120,false);need(mode=="pickup"||mode=="delivery",400,"履约方式无效");if(mode=="delivery"){need(!dest.empty(),400,"请填写房间号");dest=env("DELIVERY_BUILDING")+" "+dest;need(dest.size()<=120,400,"地址过长");}else dest="";
 auto items=a["items"];need(items.isArray()&&items.size()>0&&items.size()<=20,400,"购物车无效");std::map<int,S> flavors;std::map<int,std::pair<int,int>> cart;for(auto&i:items){need(i["id"].isInt()&&i["qty"].isInt()&&i["cents"].isInt(),400,"菜品格式错误");int id=i["id"].asInt(),n=i["qty"].asInt();need(id>0&&n>0&&n<=30&&!cart.count(id),400,"数量或菜品无效");auto f=text(i,"flavor",20,false);need(f.empty()||f=="原味"||f=="少辣"||f=="香辣",400,"口味无效");flavors[id]=f;cart[id]={n,i["cents"].asInt()};}
 Tx tx(d);S intent=hash(dump(a));d.run("INSERT INTO orders(customer,req,intent,mode,destination,note,cents) VALUES("+d.q(who)+","+d.q(k)+","+d.q(intent)+","+d.q(mode)+","+d.q(dest)+","+d.q(note)+",0) ON DUPLICATE KEY UPDATE id=id");auto v=d.run("SELECT id,intent,cents FROM orders WHERE customer="+d.q(who)+" AND req="+d.q(k)+" FOR UPDATE")[0];need(intent==v[1],409,"请求号已用于其他订单");S id=v[0];if(v[2]=="0"){d.run("UPDATE orders SET trade_no="+d.q(token().substr(0,32))+",state='unpaid' WHERE id="+id);int total=0;for(auto&[pid,nc]:cart){auto [n,c]=nc;S x=std::to_string(pid),qty=std::to_string(n);auto z=d.run("SELECT CONCAT(name,' · ',variant),cents,stock,available FROM products WHERE id="+x+" FOR UPDATE");need(!z.empty()&&z[0][3]=="1"&&std::stoi(z[0][2])>=n,409,"有菜品已售罄或库存不足，请重新选择");need(std::stoi(z[0][1])==c,409,"价格已变动，请重新确认");total+=n*c;d.run("UPDATE products SET stock=stock-"+qty+" WHERE id="+x);d.run("INSERT INTO `lines` VALUES("+id+","+x+","+d.q(z[0][0]+(flavors[pid].empty()?S():" · "+flavors[pid]))+","+qty+","+std::to_string(c)+")");}d.run("UPDATE orders SET cents="+std::to_string(total)+" WHERE id="+id);d.run("INSERT INTO events(oid,state) VALUES("+id+",'unpaid')");}tx.commit();out["id"]=id;return out;}
 if(p=="/api/orders"){S before=r->getParameter("before");need(before.empty()||std::regex_match(before,std::regex("[0-9]{1,18}")),400,"游标无效");out["items"]=J(Json::arrayValue);for(auto&v:d.run("SELECT id,state,mode,cents,paid FROM orders WHERE "+owner+(before.empty()?"":" AND id<"+before)+" ORDER BY id DESC LIMIT 50")){J j;j["id"]=v[0];j["state"]=v[1];j["mode"]=v[2];j["cents"]=std::stoi(v[3]);j["paid"]=std::stoi(v[4]);out["items"].append(j);}return out;}
 S id=r->method()==Get?r->getParameter("id"):text(a,"id",18);need(std::regex_match(id,std::regex("[1-9][0-9]{0,17}")),400,"订单号无效");Tx tx(d);auto v=d.run("SELECT state,cents,mode,destination,note,paid,COALESCE(trade_no,'') FROM orders WHERE id="+id+" AND "+owner+" FOR UPDATE");need(!v.empty(),404,"找不到订单");auto s=v[0][0];
 if(p=="/api/state"){auto to=text(a,"state",16);need(v[0][6].empty()||!((to=="cancelled"||to=="rejected")&&v[0][5]!="0"),409,"已支付订单须先联系门店退款");need(allowed(s,to,staff),409,"订单状态已变化或操作无效");auto reason=text(a,"reason",120,false);need(to!="rejected"||!reason.empty(),400,"请填写拒单原因");if(to=="cancelled"||to=="rejected")d.run("UPDATE products p JOIN `lines` l ON l.pid=p.id SET p.stock=p.stock+l.qty WHERE l.oid="+id);d.run("UPDATE orders SET state="+d.q(to)+(to=="done"?",paid=cents":"")+" WHERE id="+id);d.run("INSERT INTO events(oid,state,reason) VALUES("+id+","+d.q(to)+","+d.q(reason)+")");}
 else if(p=="/api/send"){auto msg=text(a,"body",500),k=key(a),sender=staff?S("staff"):S("customer");d.run("INSERT INTO messages(oid,sender,req,body) VALUES("+id+","+d.q(sender)+","+d.q(k)+","+d.q(msg)+") ON DUPLICATE KEY UPDATE id=id");}
 else {out["id"]=id;out["state"]=s;out["paid"]=std::stoi(v[0][5]);out["onlinePay"]=!v[0][6].empty();out["mode"]=v[0][2];out["destination"]=v[0][3];out["note"]=v[0][4];out["cents"]=std::stoi(v[0][1]);out["lines"]=J(Json::arrayValue);for(auto&l:d.run("SELECT label,qty,cents FROM `lines` WHERE oid="+id+" ORDER BY pid")){J j;j["label"]=l[0];j["qty"]=std::stoi(l[1]);j["cents"]=std::stoi(l[2]);out["lines"].append(j);}out["messages"]=J(Json::arrayValue);for(auto&l:d.run("SELECT sender,body FROM (SELECT id,sender,body FROM messages WHERE oid="+id+" ORDER BY id DESC LIMIT 100) m ORDER BY id")){J j;j["sender"]=l[0];j["body"]=l[1];out["messages"].append(j);}auto ev=d.run("SELECT reason FROM events WHERE oid="+id+" ORDER BY id DESC LIMIT 1");out["reason"]=ev.empty()?"":ev[0][0];}tx.commit();return out;}
int main(){for(auto k:{"DB_HOST","DB_NAME","DB_USER","DB_PASSWORD","DELIVERY_BUILDING"})env(k);if(env("STAFF_TOKEN").size()<32)return 2;curl_global_init(CURL_GLOBAL_DEFAULT);auto f=[](const HttpRequestPtr&r,std::function<void(const HttpResponsePtr&)>&&cb){J j;int status=200;try{j=handle(r);}catch(const Err&e){status=e.code;j["error"]=e.text;}catch(...){status=500;j["error"]="服务暂不可用";}auto res=HttpResponse::newHttpJsonResponse(j);res->setStatusCode((HttpStatusCode)status);res->addHeader("Cache-Control","no-store");cb(res);};for(auto p:{"mobile/menu","mobile/catalog","mobile/challenge","menu","orders","detail","inventory","spotlight"})app().registerHandler(S("/api/")+p,f,{Get});for(auto p:{"mobile/avatar","mobile/catalog","mobile/login","mobile/register","mobile/logout","login","create","state","send","availability","catalog-delete","catalog-edit","catalog-add","feature","catalog-group","catalog-options"})app().registerHandler(S("/api/")+p,f,{Post});app().setClientMaxBodySize(16384).setThreadNum(8).addListener("0.0.0.0",8080).run();}


