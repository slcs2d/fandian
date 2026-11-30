// Account and session storage is separate from WeChat identities.
#include <openssl/evp.h>
S mobileVerifier(const S& password,const S& salt){
 unsigned char digest[32];
 if(PKCS5_PBKDF2_HMAC(password.data(),password.size(),(const unsigned char*)salt.data(),salt.size(),600000,EVP_sha256(),sizeof(digest),digest)!=1)throw std::runtime_error("password hash");
 return hex(digest,sizeof(digest));
}
Row mobileIdentity(DB& d,const HttpRequestPtr& r){
 auto a=r->getHeader("authorization");need(a.starts_with("Bearer ")&&a.size()==71,401,"请先登录");
 auto rows=d.run("SELECT s.name, a.role FROM mobile_sessions s JOIN mobile_accounts a ON a.name=s.name WHERE s.digest="+d.q(hash(a.substr(7)))+" AND expires>UTC_TIMESTAMP()");
 need(!rows.empty(),401,"登录已过期，请重新登录");return rows[0];
}
J mobileAccount(DB& d,const S& p,const J& a,const HttpRequestPtr& r){
 J out(Json::objectValue);
 if(p=="/api/mobile/avatar"){
  auto name=mobileIdentity(d,r)[0];need(a.size()==1&&a.isMember("rgb56"),400,"只接受头像像素");
  auto v=text(a,"rgb56",12544,false);need(a["rgb56"].isString(),400,"头像格式错误");
  if(v.empty())d.run("DELETE FROM mobile_avatars WHERE name="+d.q(name));
  else{need(v.size()==12544&&v.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/")==S::npos,400,"头像格式错误");
   d.run("INSERT INTO mobile_avatars(name,rgb56) VALUES("+d.q(name)+","+d.q(v)+") ON DUPLICATE KEY UPDATE rgb56="+d.q(v));}
  out["ok"]=true;return out;
 }
 if(p=="/api/mobile/challenge"){
  auto id=token();unsigned char b[2];if(RAND_bytes(b,2)!=1)throw std::runtime_error("random");int x=3+b[0]%48,y=2+b[1]%37;
  d.run("DELETE FROM mobile_challenges WHERE expires<=UTC_TIMESTAMP() LIMIT 500");
  d.run("INSERT INTO mobile_challenges VALUES("+d.q(id)+","+d.q(std::to_string(x+y))+",UTC_TIMESTAMP()+INTERVAL 2 MINUTE)");
  out["id"]=id;out["question"]=std::to_string(x)+" + "+std::to_string(y)+" = ?";return out;
 }
 if(p=="/api/mobile/logout"){
  mobileIdentity(d,r);d.run("DELETE FROM mobile_sessions WHERE digest="+d.q(hash(r->getHeader("authorization").substr(7))));out["ok"]=true;return out;
 }
 bool reg=p=="/api/mobile/register";need(reg||p=="/api/mobile/login",404,"接口不存在");
 auto name=text(a,"name",32),pw=text(a,"password",128);
 need(std::regex_match(name,std::regex("[a-z0-9_]{4,32}")),400,"账号须为 4 至 32 位小写字母、数字或下划线");
 if(reg){
  need(!a.isMember("role"),400,"注册不能指定身份");need(std::count_if(pw.begin(),pw.end(),[](unsigned char ch){return (ch&0xc0)!=0x80;})>=10,400,"密码至少需要 10 个字符");
  auto id=text(a,"id",64),answer=text(a,"answer",8);Tx one(d);
  auto rows=d.run("SELECT answer FROM mobile_challenges WHERE id="+d.q(id)+" AND expires>UTC_TIMESTAMP() FOR UPDATE");
  d.run("DELETE FROM mobile_challenges WHERE id="+d.q(id));one.commit();
  need(!rows.empty()&&rows[0][0]==answer,400,"验证码错误或过期，请换一题");
  auto salt=token(),v=mobileVerifier(pw,salt);
  d.run("INSERT IGNORE INTO mobile_accounts(name,salt,verifier) VALUES("+d.q(name)+","+d.q(salt)+","+d.q(v)+")");
  need(mysql_affected_rows(d.m.get())==1,409,"账号已被使用");out["ok"]=true;return out;
 }
 Tx tx(d);auto rows=d.run("SELECT salt,verifier,role,COALESCE(locked_until>UTC_TIMESTAMP(),0),failures FROM mobile_accounts WHERE name="+d.q(name)+" FOR UPDATE");
 need(rows.empty()||rows[0][3]=="0",429,"尝试过多，请稍后再试");
 auto v=mobileVerifier(pw,rows.empty()?S(64,'0'):rows[0][0]);
 if(rows.empty()||CRYPTO_memcmp(v.data(),rows[0][1].data(),64)!=0){
  if(!rows.empty())d.run("UPDATE mobile_accounts SET locked_until=IF(failures>=4,UTC_TIMESTAMP()+INTERVAL 5 MINUTE,NULL),failures=IF(failures>=4,0,failures+1) WHERE name="+d.q(name));
  tx.commit();throw Err{401,"账号或密码不正确"};
 }
 auto t=token();d.run("UPDATE mobile_accounts SET failures=0,locked_until=NULL WHERE name="+d.q(name));
 d.run("DELETE FROM mobile_sessions WHERE expires<=UTC_TIMESTAMP() LIMIT 100");
 S lifetime=a["remember"].isBool()&&a["remember"].asBool()?"30 DAY":"12 HOUR";d.run("INSERT INTO mobile_sessions VALUES("+d.q(hash(t))+","+d.q(name)+",UTC_TIMESTAMP()+INTERVAL "+lifetime+")");tx.commit();
 auto avatar=d.run("SELECT rgb56 FROM mobile_avatars WHERE name="+d.q(name));out["rgb56"]=avatar.empty()?S():avatar[0][0];out["token"]=t;out["name"]=name;out["role"]=rows[0][2];return out;
}
