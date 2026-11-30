// Public catalog only: no merchant secret, no payment, no network write endpoint.
const cfg=require('./config');
const recordsKey='fandian.private-list:'+cfg.origin;
async function menu(){return new Promise((ok,no)=>wx.request({url:cfg.origin+'/api/menu',method:'GET',timeout:8000,success:r=>{if(r.statusCode===200 && r.data && Array.isArray(r.data.items))ok(r.data);else no(new Error('菜单暂不可用，请稍后重试'))},fail:()=>no(new Error('连接中断，显示的可能是上次价格'))}))}
async function api(p,a={}){
 if(p==='menu')return menu();
 const records=()=>wx.getStorageSync(recordsKey)||[];
 if(p==='orders')return {items:records()};
 if(p==='create'){
  const found=records().find(i=>i.key===a.key);if(found)return {id:found.id};
  const catalog=await menu(),lines=a.items.map(l=>{const i=catalog.items.find(x=>x.id===l.id);if(!i||i.cents!==l.cents||l.qty>i.stock)throw Object.assign(new Error('菜品或价格已更新，请重新确认'),{status:409});return {label:[i.name,i.variant,l.flavor].filter(Boolean).join(' · '),qty:l.qty,cents:i.cents}});
  const data=records(),again=data.find(i=>i.key===a.key);if(again)return {id:again.id};const id=a.key, entry={id,key:a.key,state:'pending',mode:'pickup',lines,cents:lines.reduce((s,i)=>s+i.qty*i.cents,0),messages:[]};wx.setStorageSync(recordsKey,[entry,...data].slice(0,50));return {id};
 }
 const data=records(),order=data.find(o=>o.id===a.id);if(!order)throw new Error('找不到这条记录');if(p==='detail')return order;if(p==='state'&&a.state==='cancelled'&&order.state==='pending'){order.state='cancelled';wx.setStorageSync(recordsKey,data);return {}}throw new Error('当前仅开放菜单');
}
module.exports={api,preview:true,login:()=>Promise.reject(new Error('浏览菜单无需登录'))};
