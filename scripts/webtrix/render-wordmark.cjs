const fs=require('node:fs'),path=require('node:path');
const {chromium}=require('playwright');
const source=fs.readFileSync('src/controller/src/studio_art.hpp','utf8').split('RectF box;')[0];
const contours=[...source.matchAll(/contour\((lettering|monogram|cuts),\{([\s\S]*?)\}\);/g)].map(m=>({kind:m[1],points:[...m[2].matchAll(/\{(\d+),(\d+)\}/g)].map(p=>[+p[1],+p[2]])}));
if(contours.length!==10)throw Error('Unexpected native contour count: '+contours.length);
(async()=>{
 const b=await chromium.launch({channel:'chrome',headless:true});
 try{
  const p=await b.newPage();
  const data=await p.evaluate(contours=>{
    const c=document.createElement('canvas'); c.width=2170;c.height=725;
    const x=c.getContext('2d');
    const make=arr=>{const p=new Path2D();for(const {points} of arr){p.moveTo(...points[0]);for(const q of points.slice(1))p.lineTo(...q);p.closePath()}return p};
    const reds=[contours[0]], y=[contours[1]], gold=contours.filter(o=>o.kind==='monogram'), rest=contours.slice(5);
    const gradient=(stops)=>{const g=x.createLinearGradient(80,96,160,638);for(const [p,v] of stops)g.addColorStop(p,v);return g};
    const metal=(a,colors,rim)=>{
      const shape=make(a);
      x.save();x.fillStyle=gradient(colors);x.fill(shape,'evenodd');
      x.clip(shape,'evenodd');
      x.lineJoin='round';x.lineWidth=14;x.strokeStyle=gradient(rim);x.stroke(shape);
      x.lineWidth=3;x.strokeStyle=gradient([[0,'#fff1ca'],[.45,'#ffe7ae'],[.53,'#321018'],[.8,'#f7c982'],[1,'#5a301a']]);x.globalAlpha=.72;x.stroke(shape);
      x.restore();
    };
    metal(reds,[[0,'#ff6475'],[.13,'#f03550'],[.28,'#a80e2a'],[.49,'#700b20'],[.52,'#ef3452'],[.65,'#bc1534'],[.87,'#811128'],[1,'#510a19']],[[0,'#ffe4bc'],[.20,'#ff9b9c'],[.44,'#4f0719'],[.51,'#ff8b85'],[.75,'#f35a6b'],[1,'#390714']]);
    metal(y,[[0,'#fff0ce'],[.20,'#fff7df'],[.45,'#c89c55'],[.52,'#fff0c6'],[.71,'#dbc18a'],[1,'#9e652b']],[[0,'#fff9de'],[.38,'#fce7af'],[.52,'#674019'],[.75,'#ffdf9f'],[1,'#6e4119']]);
    metal(gold,[[0,'#fff0a4'],[.17,'#dba54b'],[.37,'#9b5b20'],[.48,'#f9c760'],[.54,'#ffe7a3'],[.72,'#bd7e2c'],[1,'#74401a']],[[0,'#fff2b9'],[.36,'#f7ce7a'],[.47,'#69401a'],[.58,'#ffeaad'],[1,'#66411a']]);
    x.fillStyle=gradient([[0,'#fff1c1'],[.48,'#fff0b6'],[1,'#b06d24']]);x.globalAlpha=.75;x.fill(make(contours.filter(o=>o.kind==='cuts')));x.globalAlpha=1;
    metal(rest,[[0,'#fff5de'],[.22,'#fff1d4'],[.44,'#c2a178'],[.52,'#fff0ce'],[.72,'#d6b889'],[1,'#976d40']],[[0,'#fff8e9'],[.42,'#f5e4be'],[.53,'#785437'],[.7,'#ffe4ac'],[1,'#6a4729']]);
    return c.toDataURL('image/png').split(',')[1]
  },contours);
  fs.writeFileSync('website/assets/fyxcams-wordmark-metallic.png',Buffer.from(data,'base64'));
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exit(1)});
