# 饭点 FanDian

[![Checks](https://github.com/slcs2d/fandian/actions/workflows/checks.yml/badge.svg)](https://github.com/slcs2d/fandian/actions/workflows/checks.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-3da639.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Android%20%7C%20WeChat-informational)](README.md)

一个面向单门店的点餐与菜单管理项目。同一份 MySQL 菜单供 Windows 店长工作台、安卓 App 和微信小程序使用。店长修改价格、规格、配图或上下架后，在线顾客端会在刷新后看到变化；保存的历史餐单不会跟着改价。

![饭点店长端图标](manager/manager-icon.svg)

| 目录 | 内容 |
|---|---|
| `manager/` | 主力 Windows 店长端：Qt 5 Widgets、C++、libcurl。管菜品和规格，查看库存，检查与部署服务器服务。 |
| `android/` | 原生 Java 顾客/店长 App，含账号、餐袋、餐单夹、主题以及签名更新逻辑。保存餐单不扣款。 |
| `mini/` | 微信原生小程序：点餐、订单与支付接口。正式支付需自有商户资质和真机联调。 |
| `server/`、`database/` | Drogon/C++ 服务与 MySQL 建表、迁移和示例菜单。 |
| `admin/`、`demo/` | Node.js 门店后台与不依赖数据库的本机菜单示例。 |
| `pay/`、`desk/` | 可选 Go 微信支付服务、独立 Qt 6/QML 接单台；与上面的 Qt 5 店长端不是同一程序。 |
| `download-site/` | 安卓下载页模板，不附 APK；发布自己的签名版本后再启用下载入口。 |

## 最快看效果：只在本机运行

用 Node.js 22+，在仓库根目录执行 `node admin/server.cjs --local`，打开 `http://127.0.0.1:18768`。修改演示价格会写入 `demo/catalog-data.js`，不会连接生产门店。运行 `node --test tests/client.test.cjs tests/shared-menu.test.cjs` 可验证价格同步、历史快照和订单重试逻辑。

## 部署自己的门店

1. 将仓库放到 Linux 操作账号的 `~/fandian`。安装 Docker Compose、curl、python3 和 flock。`cp .env.example .env && chmod 600 .env`；设置不同的数据库密码、随机的 `STAFF_TOKEN`（至少 32 字节）、管理密码（至少 24 位）、配送楼栋。保留模板中用于 SSH 通道的 `ADMIN_ORIGIN` 和 Linux `COMPOSE_FILE`。真实值只保存在服务器。
2. `sudo docker compose config --quiet` 后运行 `sudo docker compose up -d --build`。检查 `sudo docker compose ps` 和 `curl -fsS http://127.0.0.1:8080/api/menu`。空库首次启动自动使用 `database/schema.sql`；旧数据卷先备份，不要重复导入建表脚本或删除卷。菜单为空是正常的。
3. 安卓和店长端需要可信 HTTPS 域名。`android/edge.nginx` 是手机接口示例：替换域名、配置自己证书，并让 admin 容器能写挂载的照片目录。只代理所需接口，不要向公网开放数据库、管理台或通用店员接口。微信小程序域名及可选支付另见 [微信联调说明](微信收款联调.md)。
4. 修改 `android/src/cn/fandian/mobile/Main.java` 和 `manager/transport.cpp` 中的 `store.example.invalid`，并将 `manager/session.h` 的凭据名称改为该门店唯一名称；公开源码使用系统信任库，不附原门店 CA。小程序配置在 `mini/config.js`、`mini/project.config.json`。不要关闭 TLS 或 SSH 主机校验。
5. 正常注册自己的账号后，仅由服务器管理员运行 `bash android/account-deploy/grant-manager.sh` 授予店长角色。没有内置店长密码。管理后台需要隧道时，通过已验证的 SSH 身份把本机 `127.0.0.1:18768` 转发至服务器同一回环端口，不要绑定到公网。

## 构建客户端

- **Windows**：见 [Qt 构建与测试](manager/构建.md)。配套 SSH 操作见 [服务器部署](DEPLOYMENT.md)。
- **Android**：准备可用的 JDK、Android 35 平台和带 `aapt2`、`d8`、`zipalign`、`apksigner` 的 Windows Build Tools；配置 `JAVA_HOME` 和 PATH。运行 `android/build.ps1 -Tools <build-tools目录> -AndroidJar <android.jar> -Stage <空构建目录> -KeyStore <自己的密钥库> -Apk <输出.apk>`；使用别名 `fandian`，在当前进程安全设置 `FD_KS_PASS`，不要提交密码。覆盖更新必须与旧包同签名且 versionCode 更高；`android/publish.py` 仅供维护者在验证 APK 后发布。
- **微信**：在微信开发者工具导入 `mini/`。发布前替换占位 AppID、HTTPS 域名和商家联系方式；`node tests/release-check.cjs` 会故意拒绝模板配置。

源码不等于可直接营业的门店，尤其不代表已通过微信审核或支付验收。示例照片来源见 [第三方素材](THIRD_PARTY.md)。

## 许可证

本项目以 [MIT 许可证](LICENSE) 发布。示例餐品图来自 Pexels（非门店实拍），来源与许可见 [第三方素材](THIRD_PARTY.md)。源码不等于可直接营业的门店，也不代表已通过微信审核或支付验收。
