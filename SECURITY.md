# 安全说明

## 报告问题

请通过 GitHub 仓库 **Security** 标签页的「Report a vulnerability」私下报告，不要直接开公开 issue。

请附上：影响范围、复现步骤、涉及文件或接口。收到后会在 7 天内回复。

## 这个仓库里有什么、没有什么

- **没有**：`.env`、数据库密码、`STAFF_TOKEN`、`ADMIN_PASSWORD`、微信商户 API 证书与私钥（`keys/`）、真实 AppID/AppSecret、真实门店域名。
- 所有凭据都通过环境变量注入，模板见 `.env.example`（全部为空值）。
- `mini/config.js`、`mini/project.config.json`、`manager/transport.cpp`、`android/src/**/Main.java` 中是**占位符**（`replace.invalid`、`touristappid`、`store.example.invalid`），不是可直接营业的配置。
- 仓库**不包含**签名 APK、可执行文件或任何发布产物。

## 默认安全姿态

- 数据库、API、管理后台、支付服务默认只监听 `127.0.0.1`，由反向代理对外暴露。
- 管理后台要求独立强密码；店长端使用 Bearer 令牌；支付通知校验微信签名、商户号、金额与币种。
- 部署脚本不会上传源码、不迁移数据库、不自动回滚。

## 使用者的责任

- 自己生成所有密码与令牌（`STAFF_TOKEN` ≥ 32 字节，`ADMIN_PASSWORD` ≥ 24 位）。
- 不要把数据库或管理台暴露到公网；跨公网使用请走 VPN 或 SSH 隧道。
- 微信支付需要商家自己的商户号、API 证书和真机联调；源码本身**不等于**已通过微信审核或支付验收。
- 若发现本仓库误提交了任何真实凭据，请立即通过上面渠道报告，并自行在商户平台轮换。
