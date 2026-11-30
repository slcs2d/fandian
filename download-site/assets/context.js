const tip=document.getElementById('context');const ua=navigator.userAgent;
const hints=[];if(/iPhone|iPad|iPod/i.test(ua))hints.push('这是安卓安装包，不能在 iPhone 或 iPad 上安装。');else if(/MicroMessenger/i.test(ua))hints.push('微信内若无法下载，请点右上角「···」，选择在浏览器打开。');if(hints.length){tip.textContent=hints.join(' ');tip.hidden=false;}
