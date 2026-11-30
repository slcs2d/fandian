const cfg=require('./config');
module.exports=cfg.mode==='catalog'?require('./public-catalog'):require('./live-api');
