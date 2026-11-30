const fs=require('node:fs'),path=require('node:path');const root=path.join(__dirname,'..'),cfg=require('../mini/config'),proj=require('../mini/project.config.json');let issues=[];
if(!/^wx[0-9a-f]{16}$/i.test(proj.appid))issues.push('替换为商家的正式 AppID');
try{let u=new URL(cfg.origin);if(u.protocol!=='https:'||/\.invalid$|localhost/.test(u.hostname))throw Error()}catch{issues.push('配置正式 HTTPS 服务域名')}
if(!cfg.contact||cfg.contact.includes('待商家'))issues.push('填写商家隐私联系渠道');if(!proj.setting.urlCheck)issues.push('开启开发者工具域名校验');if(issues.length){console.error(issues.join('\n'));process.exitCode=1}else console.log('静态配置通过；仍须真机、数据库、权限和审核验收。');
