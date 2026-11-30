#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <QUrlQuery>
class Api: public QObject{Q_OBJECT
 QNetworkAccessManager net; QString base,token;
public: Q_INVOKABLE QString key(){return QUuid::createUuid().toString(QUuid::WithoutBraces);}
 Q_INVOKABLE bool configure(QString b,QString t){QUrl u(b);if(u.scheme()!="https"||u.host().isEmpty()||!u.userInfo().isEmpty()||u.hasQuery()||u.hasFragment()||t.trimmed().size()<32)return false;base=b.trimmed();while(base.endsWith('/'))base.chop(1);token=t.trimmed();return true;}
 Q_INVOKABLE void call(QString tag,QString path,QVariantMap data,bool post){QUrl u(base+"/api/"+path);QUrlQuery q;if(!post){for(auto i=data.cbegin();i!=data.cend();++i)q.addQueryItem(i.key(),i.value().toString());u.setQuery(q);}QNetworkRequest req(u);req.setRawHeader("Authorization","Bearer "+token.toUtf8());req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);req.setTransferTimeout(12000);req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");auto rep=post?net.post(req,QJsonDocument(QJsonObject::fromVariantMap(data)).toJson()):net.get(req);connect(rep,&QNetworkReply::finished,this,[this,rep,tag]{auto doc=QJsonDocument::fromJson(rep->readAll());auto o=doc.object();int status=rep->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();bool ok=status>=200&&status<300&&doc.isObject();emit result(tag,ok,o.toVariantMap(),o.value("error").toString(ok?QString():rep->errorString()));rep->deleteLater();});}
signals:void result(QString tag,bool ok,QVariantMap data,QString error);
};
int main(int argc,char**argv){QGuiApplication app(argc,argv);Api api;QQmlApplicationEngine engine;engine.rootContext()->setContextProperty("api",&api);engine.load(QUrl("qrc:/Main.qml"));if(engine.rootObjects().isEmpty())return 1;return app.exec();}
#include "main.moc"
