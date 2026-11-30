const money=n=>(n/100).toFixed(2);
const state=(s,m)=>({unpaid:'待微信付款',expired:'支付已超时',pending:'待接单',cooking:'备餐中',ready:m==='delivery'?'配送中':'可自提',done:'已完成',cancelled:'已取消',rejected:'已拒单'})[s]||s;
function basket(menu,cart){return menu.filter(i=>cart[i.id]>0).map(i=>({id:i.id,qty:cart[i.id],cents:i.cents}))}
module.exports={money,state,basket};
