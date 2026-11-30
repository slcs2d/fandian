#!/bin/bash
# Run on the server only, after confirming the username in the owner's own app.
set -eu
cd ~/fandian
read -rp '请输入你本人刚注册并验证过的账号：' name
[[ $name =~ ^[a-z0-9_]{4,32}$ ]] || { echo '账号格式不正确';exit 1; }
read -rp "确认将 $name 设为店长？输入完整账号确认：" confirm
[[ $confirm == "$name" ]] || exit 1
printf "UPDATE mobile_accounts SET role='manager' WHERE name='%s'; SELECT name,role FROM mobile_accounts WHERE name='%s';
" "$name" "$name" | sudo -n docker compose exec -T db sh -c 'MYSQL_PWD="$MYSQL_PASSWORD" exec mysql -u"$MYSQL_USER" "$MYSQL_DATABASE"'
