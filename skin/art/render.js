// Draws every picture in pages.js into ../images and writes ../layout.json. Needs Playwright with Chromium:  node skin/art/render.js
const {chromium}=require('playwright'),fs=require('fs'),path=require('path');
(async()=>{const dir=path.join(__dirname,'..','images'),b=await chromium.launch({args:['--allow-file-access-from-files']});
 fs.rmSync(dir,{recursive:true,force:true});fs.mkdirSync(dir,{recursive:true});
 const open=async()=>{const p=await b.newPage();p.on('pageerror',e=>{console.error(e.message);process.exit(1)});await p.goto('file://'+path.join(__dirname,'art.html'));return [p,await p.evaluate(()=>names())]};
 const data={},tabs=await Promise.all([0,1,2,3].map(open)),list=tabs[0][1];
 await Promise.all(tabs.map(async([p],t)=>{for(let i=t;i<list.length;i+=tabs.length){const n=list[i].name;const d=await p.evaluate(n=>render(n),n);data[n]=d}}));
 // pictures that look the same are kept once: the MPC holds every one in memory
 const kept={};for(const o of list){const d=data[o.name];if(!kept[d]){kept[d]=o.name;fs.writeFileSync(path.join(dir,o.name+'.png'),Buffer.from(d,'base64'))}o.file=kept[d]}
 fs.writeFileSync(path.join(__dirname,'..','layout.json'),'[\n'+list.map(o=>' '+JSON.stringify(o)).join(',\n')+'\n]\n');await b.close();console.log(list.length+' pictures, '+Object.keys(kept).length+' files')})();
