#include "transport.h"
#include <curl/curl.h>
static size_t collect(char *p,size_t s,size_t n,void *ctx){auto& b=*static_cast<QByteArray*>(ctx);size_t count=s*n;if(count>size_t(2*1024*1024-b.size()))return 0;b.append(p,int(count));return count;}
Reply request(bool tunnel,QString route,QByteArray auth,QByteArray nonce,QJsonObject obj,bool post){
    static const bool init=curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK;
    Reply out; auto* c=init?curl_easy_init():nullptr;if(!c){out.error="无法初始化网络";return out;}
    QByteArray url=(tunnel?"http://127.0.0.1:18768/":"https://store.example.invalid/mobile/")+route.toLatin1(),buf,body=QJsonDocument(obj).toJson(QJsonDocument::Compact);
    bool upload=(route=="photo"||route=="v2/merchant/photo")&&post;
    bool download=QRegularExpression("^photos/u[0-9a-f]{19}\\.jpg$").match(route).hasMatch()&&!post;
    if(upload)body=QByteArray::fromBase64(obj["jpeg"].toString().toLatin1());
    curl_slist* headers=nullptr;auto header=[&](QByteArray h){headers=curl_slist_append(headers,h.constData());};
    if(!auth.isEmpty())header("Authorization: "+auth);
    if(post){header(upload?"Content-Type: image/jpeg":"Content-Type: application/json");if(tunnel){header("Origin: http://127.0.0.1:18768");header("X-Fandian-Write: "+nonce);}}
    // Public distribution uses the native Windows trust store.
    auto opt=curl_easy_setopt(c,CURLOPT_SSL_OPTIONS,long(CURLSSLOPT_NATIVE_CA));
    curl_easy_setopt(c,CURLOPT_URL,url.constData());curl_easy_setopt(c,CURLOPT_PROXY,"");curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,0L);
    curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT_MS,6000L);curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,15000L);curl_easy_setopt(c,CURLOPT_HTTPHEADER,headers);
    curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,collect);curl_easy_setopt(c,CURLOPT_WRITEDATA,&buf);
    if(post){curl_easy_setopt(c,CURLOPT_POSTFIELDS,body.constData());curl_easy_setopt(c,CURLOPT_POSTFIELDSIZE,long(body.size()));}
    auto result=(!tunnel && opt!=CURLE_OK)?opt:curl_easy_perform(c);long status=0;curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);out.http=int(status);
    if(result!=CURLE_OK)out.error=(tunnel?QString("管理通道未连接，请确认 SSH 窗口保持打开。"):QString("连接门店失败，请检查网络和证书。"))+" ("+QString::number(result)+")";
    else if(download && status==200){out.bytes=buf;}
    else {auto doc=QJsonDocument::fromJson(buf);out.data=doc.object();if(status<200||status>=300)out.error=out.data.value("error").toString(QString("请求失败（HTTP %1）").arg(status));else if(!doc.isObject())out.error="门店返回的数据格式异常";}
    curl_slist_free_all(headers);curl_easy_cleanup(c);return out;
}
