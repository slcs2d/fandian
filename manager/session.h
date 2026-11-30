#pragma once
#include <QtCore>
namespace Keep {
#ifdef FD_MANAGER_TEST
static QPair<QString,QByteArray> cache;
static auto read(){return cache;} static bool write(QString n,QByteArray a){cache={n,a};return true;} static void clear(){cache={};}
#else
}
#include <windows.h>
#include <wincred.h>
namespace Keep {
static wchar_t target[]=L"FanDian/store.example.invalid/manager/session-v1";
static QPair<QString,QByteArray> read(){PCREDENTIALW c=nullptr;if(!CredReadW(target,CRED_TYPE_GENERIC,0,&c))return {};QPair<QString,QByteArray> pair{QString::fromWCharArray(c->UserName),QByteArray((const char*)c->CredentialBlob,c->CredentialBlobSize)};CredFree(c);if(!QRegularExpression("^Bearer [0-9a-f]{64}$").match(QString::fromLatin1(pair.second)).hasMatch())return {};return pair;}
static bool write(QString n,QByteArray a){CREDENTIALW c{};c.Type=CRED_TYPE_GENERIC;c.Persist=CRED_PERSIST_LOCAL_MACHINE;c.TargetName=target;c.UserName=(LPWSTR)n.utf16();c.CredentialBlob=(LPBYTE)a.data();c.CredentialBlobSize=a.size();return CredWriteW(&c,0);}
static void clear(){CredDeleteW(target,CRED_TYPE_GENERIC,0);}
#endif
}
