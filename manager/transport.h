#pragma once
#include <QtCore>
struct Reply { int http=0; QJsonObject data; QString error; QByteArray bytes; bool ok()const{return error.isEmpty();} };
// Only fixed origins, and no redirects or proxying of credentials.
Reply request(bool tunnel, QString route, QByteArray auth={}, QByteArray nonce={}, QJsonObject payload={}, bool post=false);
