// Every picture on Drumline's six pages. bg(): a page with its fixed words. put(): one picture placed on a page.
// The size and place of each picture go to layout.json, which build_skins.py turns into the MPC's touch controls.
const LOOPS=['Street Beat','Corps Cadence','Parade March','Roll Off','Flam Factory','Six Eight','Halftime Show','Homecoming','Second Line','Samba March','Show Stopper','Stadium Stomp','Boom Bap Line','Marching Trap','Drill Team','Lunch Table','Dirty South','Gated 80s','Jersey Club','Dembow Line','Afro Cadence','Praise Break','Breakbeat Line','Ghost Town'];
const STYLE=['CORPS','SHOW','STREET','CLUB'], SCOL=[RED,GOLD,BLUE,INK];
const FR=36, out=[];
function put(name,x,y,w,h,draw){out.push({name,x,y,w,h,draw})}
function strip(name,x,y,w,h,n,draw){out.push({name,x,y,w,h,frames:n,draw:c=>{for(let i=0;i<n;i++){c.save();c.translate(0,i*h);c.beginPath();c.rect(0,0,w,h);c.clip();draw(c,i,i/(n-1));c.restore()}}})}
const bg=(name,draw)=>put(name,0,0,1280,628,c=>{paper(c,1280,628);draw(c)});
const two=(name,x,y,w,h,draw)=>{for(const on of[0,1])put(name+(on?'_on':'_off'),x,y,w,h,c=>draw(c,on))};
// a button with words; small: a second line
function button(name,x,y,w,h,text,size,col,small){two(name,x,y,w,h,(c,on)=>{const[a,b]=key(c,0,0,w,h,on,col),k=on&&col!=GOLD?WHITE:INK;fit(c,text,a,b+2-(small?h*.13:0),w-26,size,k,F.b);if(small)fit(c,small,a,b+h*.21,w-22,27,on?k:SOFT,F.s)})}
// a slider with its name and room for the value. h 84
const sliders=[];
function slider(name,x,y,w,label,col,mid){sliders.push([x,y,w,label]);strip('sl_'+name,x,y+34,w,56,FR,(c,_,v)=>track(c,30,28,w-60,v,col,mid))}
const words=(c,from,to)=>sliders.slice(from,to).forEach(([x,y,w,t])=>T(c,t,x+10,y+17,F.b(30),INK,'left'));
const pageSwitch=(names,p,x,y,w,col)=>names.forEach((t,i)=>button(p+i,x+i*(w+12),y,w,62,t,32,col));

// ---- LINE
bg('bg_line',c=>{rays(c,216,320,900,22,'rgba(224,161,60,.16)');const m=document.getElementById('mascot'),h=616;c.save();c.globalCompositeOperation='darken';c.drawImage(m,4,6,m.naturalWidth/m.naturalHeight*h,h);c.restore();
 rr(c,566,10,570,122,20);c.fillStyle=INK;c.fill();rr(c,574,18,554,106,14);c.lineWidth=3;c.strokeStyle=GOLD;c.stroke();
 T(c,'When you press play on the MPC',460,156,F.s(29),SOFT,'left');panel(c,448,428,816,190,WHITE,GOLD);words(c,0,4)});
button('prev',456,10,102,122,'',10,RED);button('next',1144,10,112,122,'',10,RED);
for(const n of['prev','next'])for(const o of out.filter(o=>o.name.startsWith(n+'_'))){const d=o.draw;o.draw=c=>{d(c);const on=o.name.endsWith('on'),q=n=='prev'?-1:1,a=o.w/2+(on?2:-3),b=o.h/2+(on?2:-3);c.fillStyle=on?WHITE:RED;c.strokeStyle=INK;c.lineWidth=5;c.lineJoin='round';c.beginPath();c.moveTo(a-q*18,b-30);c.lineTo(a+q*26,b);c.lineTo(a-q*18,b+30);c.closePath();c.stroke();c.fill()}}
button('mode1',456,178,266,138,'LOOP',58,RED,'the loop plays');button('mode0',734,178,266,138,'PADS',58,BLUE,'you play its notes');
button('listen',1012,178,246,138,'LISTEN',44,GOLD,'without the MPC');button('listening',1012,178,246,138,'STOP',50,RED,'now playing');
['FIELD','INDOOR','VINTAGE','SHOW','TRAP'].forEach((t,i)=>button('kit'+i,456+i*161,330,157,84,t,34,GOLD));
slider('volume',462,436,386,'Volume',RED);slider('players',864,436,386,'Line size',GOLD);slider('intensity',462,526,386,'Intensity',RED);slider('distance',864,526,386,'Distance',BLUE);

// ---- LOOPS
bg('bg_loops',c=>STYLE.forEach((s,i)=>{const y=8+i*122;c.save();c.translate(36,y+58);c.rotate(-Math.PI/2);poster(c,s,0,0,i==2?25:28,i==3?WHITE:SCOL[i]);c.restore()}));
LOOPS.forEach((s,i)=>{const r=i/6|0,k=i%6;two('loop'+i,70+k*201,8+r*122,197,116,(c,on)=>{const[a,b]=key(c,0,0,197,116,on,SCOL[r]),q=s.split(' ');const m=q.length>2?[q[0]+' '+q[1],q[2]]:q.length>1?q:[s];m.forEach((t,j)=>fit(c,t,a,b+(j-(m.length-1)/2)*38+2,170,36,on&&r!=1?WHITE:INK,F.b))})});
button('lmode1',70,502,250,116,'LOOP',46,RED,'Play plays it');button('lmode0',328,502,250,116,'PADS',46,BLUE,'you play it');button('llisten',586,502,220,116,'LISTEN',42,GOLD);button('llistening',586,502,220,116,'STOP',44,RED);button('lnew',814,502,250,116,'NEW BEAT',42,GOLD,'a variation');button('lreset',1072,502,202,116,'UNDO',42,BLUE,'the original');

// ---- DRUMS
const COLX=i=>12+i*316, colBack=(c)=>DRUMS.forEach((d,i)=>{panel(c,COLX(i),78,308,542,WHITE,DRUM[i]);drumIcon(c,i,COLX(i)+(i==1?82:78),132,i==1?.68:.78);poster(c,d,COLX(i)+212,136,i==3?25:i==1?29:32,i==3?WHITE:DRUM[i])});
pageSwitch(['SOUND','MIX','YOUR WAVS'],'dpage',12,8,250,RED);
let n0=sliders.length;
[['pitch','Pitch',1],['tone','Tone',1],['decay','Length',0],['level','Level',0]].forEach(([k,t,m],r)=>DRUM.forEach((col,i)=>slider(k+i,COLX(i)+12,190+r*106,284,t,col,m)));
let n1=sliders.length;
[['pan','Left / right',1],['reverb','To reverb',0],['delay','To delay',0]].forEach(([k,t,m],r)=>DRUM.forEach((col,i)=>slider(k+i,COLX(i)+12,200+r*136,284,t,col,m)));
let n2=sliders.length;
DRUM.forEach((col,i)=>slider('mix'+i,COLX(i)+12,352,284,'Drum to WAV',col,0));DRUM.forEach((col,i)=>slider('wavpitch'+i,COLX(i)+12,460,284,'WAV pitch',col,1));
let n3=sliders.length;
bg('bg_drums0',c=>{colBack(c);words(c,n0,n1)});bg('bg_drums1',c=>{colBack(c);words(c,n1,n2)});
bg('bg_drums2',c=>{colBack(c);words(c,n2,n3);DRUM.forEach((col,i)=>{T(c,'WAV file',COLX(i)+22,206,F.b(30),INK,'left');rr(c,COLX(i)+16,228,276,78,14);c.fillStyle=PAPER;c.fill();c.lineWidth=4;c.strokeStyle=INK;c.stroke();T(c,'drag to choose',COLX(i)+154,326,F.s(24),SOFT);T(c,'Content/Samples/'+['Snares','Tenors','Bass','Hats'][i],COLX(i)+154,588,F.s(24),SOFT)})});

// ---- STEPS. Each cell is a drum-coloured tile with the stroke's mark
const GX=204,GW=67,MARK=[['','t','A','g','R','c','F','D','Z','O','K'],['','1','2','3','4'],['','1','2','3','4','ALL'],['','h','o','x','C'],['','2','3','4']];
const NAME=[['TAP','ACCENT','GHOST','RIMSHOT','RIM CLICK','FLAM','DRAG','BUZZ','ROLL','BACKSTICK'],['TENOR 1','TENOR 2','TENOR 3','TENOR 4'],['BASS 1','BASS 2','BASS 3','BASS 4','ALL BASS'],['HAT','OPEN HAT','CHOKE','CRASH']];
const LY=l=>l<4?34+l*88:390, LH=l=>l<4?84:62;
function mark(c,m,x,y,s,col){c.save();c.strokeStyle=c.fillStyle=col;c.lineWidth=6*s;c.lineCap=c.lineJoin='round';const L=(...p)=>{c.beginPath();p.forEach(([a,b],i)=>c[i?'lineTo':'moveTo'](x+a*s,y+b*s));c.stroke()},O=(a,b,r,f)=>{c.beginPath();c.arc(x+a*s,y+b*s,r*s,0,7);f?c.fill():c.stroke()};
 if(m=='t')O(0,0,8,1);else if(m=='A')L([-14,-14],[14,0],[-14,14]);else if(m=='g'){c.lineWidth=4*s;O(0,0,5,1);c.beginPath();c.arc(x+6*s,y,18*s,2.3,4);c.stroke();c.beginPath();c.arc(x-6*s,y,18*s,-.85,.85);c.stroke()}else if(m=='R'){L([-13,-13],[13,13]);L([13,-13],[-13,13]);}else if(m=='c'){c.lineWidth=5*s;O(0,0,14);L([-7,7],[7,-7])}
 else if(m=='F'){O(-13,3,5,1);O(7,0,11,1)}else if(m=='D'){O(-18,4,4.5,1);O(-6,4,4.5,1);O(11,0,10,1)}else if(m=='Z')L([-12,-13],[12,-13],[-12,13],[12,13]);else if(m=='O'){L([-14,8],[-4,-10]);L([-3,10],[7,-8]);L([8,12],[17,-6])}else if(m=='K'){L([-14,10],[10,-14]);O(12,10,5,1)}
 else if(m=='h'){L([-13,0],[13,0]);L([0,-13],[0,13])}else if(m=='o')O(0,0,13);else if(m=='x'){L([-10,-10],[10,10]);L([10,-10],[-10,10]);L([-16,17],[16,17])}else if(m=='C')star(c,x,y,20*s,col);else T(c,m,x,y+2,F.art((m.length>1?20:34)*s),col);c.restore()}
bg('bg_steps',c=>{for(let b=0;b<4;b++)if(!(b&1)){c.fillStyle='rgba(224,161,60,.30)';c.fillRect(GX-3+b*4*GW,4,4*GW,452)}for(let b=0;b<4;b++)T(c,String(b+1),GX+b*4*GW+31,17,F.b(26),SOFT);T(c,'RATCHET',100,410,F.b(32));T(c,'hits per step',100,438,F.s(23),SOFT);panel(c,560,466,712,154,WHITE,BLUE);[['Steps',650],['Speed',828],['Swing',1086]].forEach(([t,x])=>T(c,t,x,492,F.b(28)));for(const[x,w]of[[576,150],[740,176],[930,326]]){rr(c,x,512,w,92,14);c.fillStyle=PAPER;c.fill();c.lineWidth=4;c.strokeStyle=INK;c.stroke()}});
strip('playhead',GX,0,16*GW,34,17,(c,i)=>{if(i){const x=(i-1)*GW+31;c.fillStyle=RED;c.strokeStyle=INK;c.lineWidth=4;c.lineJoin='round';c.beginPath();c.moveTo(x-19,3);c.lineTo(x+19,3);c.lineTo(x,30);c.closePath();c.fill();c.stroke()}});
for(let l=0;l<4;l++)strip('brush'+l,6,LY(l),190,LH(l),NAME[l].length,(c,i)=>{rr(c,2,2,181,77,14);c.fillStyle=INK;c.fill();rr(c,0+2,2,176,72,12);c.fillStyle=l==3?'#4a4038':DRUM[l];c.fill();c.lineWidth=4;c.strokeStyle=INK;c.stroke();mark(c,MARK[l][i+1],90,27,.95,WHITE);fit(c,NAME[l][i],90,59,164,25,WHITE,F.b)});
for(let l=0;l<5;l++)for(let s=0;s<16;s++)strip(`cell${l}_${s}`,GX+s*GW,LY(l),62,LH(l),MARK[l].length,(c,i)=>{const h=LH(l)-4;rr(c,2,2,58,h-2,12);if(!i){c.fillStyle=(s>>2)&1?'#e9dcc0':WHITE;c.fill();c.lineWidth=3;c.strokeStyle='rgba(29,26,24,.55)';c.stroke();if(l<4){c.fillStyle='rgba(29,26,24,.16)';c.beginPath();c.arc(31,h/2+1,6,0,7);c.fill()}return}c.fillStyle=l==4?GOLD:l==3?'#4a4038':DRUM[l];c.fill();c.lineWidth=4;c.strokeStyle=INK;c.stroke();if(l==4)T(c,'x'+(i+1),31,h/2+2,F.art(24),INK);else mark(c,MARK[l][i],31,h/2+1,1,WHITE)});
for(let l=0;l<5;l++){two('tap'+l,GX,LY(l),62,LH(l),(c,on)=>{if(on){rr(c,2,2,58,LH(l)-6,12);c.fillStyle='rgba(255,250,240,.6)';c.fill()}});if(l<4)two('brushtap'+l,6,LY(l),190,LH(l),(c,on)=>{if(on){rr(c,2,2,181,77,14);c.fillStyle='rgba(255,250,240,.5)';c.fill()}})}
button('page0',8,468,130,72,'1-16',34,RED);button('page1',8,546,130,74,'17-32',34,RED);button('snew',146,468,200,72,'NEW BEAT',34,GOLD);button('sreset',146,546,200,74,'UNDO',34,BLUE);button('slisten',354,468,196,72,'LISTEN',34,GOLD);button('slistening',354,468,196,72,'STOP',34,RED);button('sclear',354,546,196,74,'CLEAR',34,BLUE);
strip('sl_swing',934,552,318,50,FR,(c,_,v)=>track(c,30,25,258,v,BLUE,false,19));

// ---- PADS
const PX=i=>12+(i%4)*156, PY=i=>8+(3-(i>>2))*122;
bg('bg_pads',c=>{panel(c,646,8,626,484,WHITE,RED);head(c,959,264,176,RED,WHITE,10);c.save();c.strokeStyle=INK;c.lineWidth=5;c.beginPath();c.moveTo(959,132);c.lineTo(959,396);c.moveTo(827,264);c.lineTo(1091,264);c.stroke();c.restore();
 for(const[x,y]of[[664,72],[974,72],[664,382],[974,382],[819,226]]){rr(c,x+5,y+5,280,76,16);c.fillStyle=INK;c.fill();rr(c,x,y,280,76,16);c.fillStyle=PAPER;c.fill();c.lineWidth=4;c.strokeStyle=INK;c.stroke()}
 T(c,'hit a pad, then give each corner a stroke',959,476,F.s(23),SOFT);T(c,'Pad corners',18,522,F.b(30),INK,'left');T(c,'corners need',310,566,F.s(23),SOFT,'left');T(c,'the track MPE on',310,594,F.s(23),SOFT,'left');T(c,'First pad',490,522,F.b(30),INK,'left');rr(c,486,542,172,76,14);c.fillStyle=WHITE;c.fill();c.lineWidth=4;c.strokeStyle=INK;c.stroke()});
for(let i=0;i<16;i++){strip('pad'+i,PX(i),PY(i),150,116,4,(c,f)=>{const hit=f&2,used=f&1;rr(c,5,5,145,111,16);c.fillStyle=INK;c.fill();rr(c,0,0,144,110,16);c.fillStyle=hit?'#f06a50':used?'#f0bd62':DIM;c.fill();if(hit||used){c.save();c.clip();dots(c,0,0,144,110,'rgba(255,255,255,.2)',10,2.4);c.restore()}rr(c,2,2,140,106,14);c.lineWidth=4;c.strokeStyle=INK;c.stroke();T(c,'A'+String(i+1).padStart(2,'0'),12,24,F.b(25),INK,'left')})}
two('padtap',12,8,150,116,(c,on)=>{if(on){rr(c,2,2,140,106,14);c.fillStyle='rgba(255,250,240,.45)';c.fill()}});
two('padsel',12,8,150,116,(c,on)=>{rr(c,5,5,134,100,11);c.lineWidth=5;c.strokeStyle=WHITE;c.stroke()});
[[664,72],[974,72],[664,382],[974,382],[819,226]].forEach(([x,y],i)=>put('spot'+i,x-6,y-6,292,88,c=>{rr(c,6,6,280,76,16);c.lineWidth=11;c.strokeStyle=INK;c.stroke();c.lineWidth=7;c.strokeStyle=GOLD;c.stroke()}));
button('corner1',14,542,140,78,'ON',38,RED);button('corner0',162,542,140,78,'OFF',38,BLUE);button('learn',664,506,300,112,'LEARN PAD 1',38,GOLD,'then hit your pad A01');button('learning',664,506,300,112,'HIT PAD A01',38,RED,'waiting for it');button('padreset',974,506,298,112,'RESET PADS',38,BLUE,'match the loop');

// ---- FX
pageSwitch(['ROLLS','SPACE'],'fpage',12,8,250,RED);
let m0=sliders.length;
slider('ratchet',34,392,370,'Ratchet',RED);slider('randvel',448,392,386,'Random velocity',GOLD);slider('flam',862,392,386,'Flam width',INK);slider('drag',448,510,386,'Drag',BLUE);slider('blur',862,510,386,'Blur',BLUE);
let m1=sliders.length;
bg('bg_fx0',c=>{panel(c,12,80,1256,286,WHITE,GOLD);poster(c,'ARPEGGIATOR',34,116,34,GOLD,'left');T(c,'hold pads and it plays them',400,118,F.s(28),SOFT,'left');T(c,'Roll speed',892,266,F.b(28),INK,'left');T(c,'Speed',34,266,F.b(28),INK,'left');panel(c,12,376,410,244,WHITE,RED);panel(c,430,376,838,244,WHITE,BLUE);words(c,m0,m1)});
['OFF','REPEAT','UP','DOWN','UP+DOWN','RANDOM','DIDDLE','AROUND'].forEach((t,i)=>button('arp'+i,30+i*153,144,150,100,t,33,GOLD));
['1/8','1/8T','1/16','1/16T','1/32','1/32T'].forEach((t,i)=>button('arprate'+i,30+i*140,284,136,68,t,34,RED));['1/16','16T','1/32','32T'].forEach((t,i)=>button('roll'+i,888+i*91,284,88,68,t,30,BLUE));
['2','3','4','MIX'].forEach((t,i)=>button('hits'+i,32+i*93,506,90,94,t,38,RED));
let m2=sliders.length;
slider('revsize',34,242,390,'Size',RED);slider('revmix',34,338,390,'Reverb amount',RED);slider('revtone',444,242,390,'Tone',RED,1);slider('revgate',444,338,390,'Gate time',RED);slider('slap',854,242,390,'Slapback',GOLD);slider('blur2',854,338,390,'Blur',GOLD);
slider('delmix',34,528,290,'Delay amount',BLUE);slider('delfb',340,528,290,'Repeats',BLUE);slider('deltone',646,528,290,'Tone',BLUE,1);
let m3=sliders.length;
const RV=[(c,x,y)=>{c.strokeRect(x-26,y-18,52,36);c.strokeRect(x-12,y-8,24,16);for(const[a,b]of[[1,1],[1,-1],[-1,1],[-1,-1]]){c.beginPath();c.moveTo(x+a*26,y+b*18);c.lineTo(x+a*12,y+b*8);c.stroke()}},(c,x,y)=>{for(let i=0;i<4;i++){c.beginPath();c.moveTo(x-30,y-15+i*10);c.quadraticCurveTo(x-10,y-25+i*10,x,y-15+i*10);c.quadraticCurveTo(x+12,y-5+i*10,x+30,y-15+i*10);c.stroke()}},(c,x,y)=>{for(const r of[34,24,13]){c.beginPath();c.ellipse(x,y,r,r*.55,0,0,7);c.stroke()}},(c,x,y,k)=>{c.beginPath();for(let i=0;i<7;i++){c.moveTo(x-32+i*7,y+18);c.lineTo(x-32+i*7,y-16+i*2)}c.stroke();c.beginPath();c.moveTo(x+18,y-20);c.lineTo(x+18,y+20);c.lineWidth=8;c.stroke()},(c,x,y)=>{c.beginPath();for(let i=0;i<8;i++){c.moveTo(x-30+i*8,y+18);c.lineTo(x-30+i*8,y+15-i*4.6)}c.stroke()},(c,x,y)=>{for(const r of[27,17,8]){c.beginPath();c.arc(x,y+14,r,Math.PI,0);c.stroke()}}];
bg('bg_fx1',c=>{panel(c,12,80,1256,358,WHITE,RED);panel(c,12,446,1256,176,WHITE,BLUE);poster(c,'DELAY',34,482,32,BLUE,'left');words(c,m2,m3)});
['ROOM','PLATE','STADIUM','GATED','REVERSE','TUNNEL'].forEach((t,i)=>two('rev'+i,30+i*205,96,200,136,(c,on)=>{const[a,b]=key(c,0,0,200,136,on,RED),k=on?WHITE:INK;c.save();c.strokeStyle=k;c.lineWidth=4.5;c.lineCap='round';RV[i](c,a,b-20,k);c.restore();T(c,t,a,b+38,F.b(33),k)}));
['1/32','1/16T','1/16','1/8T','1/8','1/8D','1/4','1/4D'].forEach((t,i)=>button('deltime'+i,196+i*96,456,93,68,t,29,BLUE));button('ping1',964,536,140,74,'PING',30,GOLD,'');button('ping0',1112,536,140,74,'STRAIGHT',30,GOLD,'');

async function names(){await Promise.all(['20px Bowlby','600 20px Tit','700 20px Tit'].map(f=>document.fonts.load(f)));await document.getElementById('mascot').decode();return out.map(({name,x,y,w,h,frames})=>({name,x,y,w,h,frames:frames||1}))}
function render(name){const o=out.find(o=>o.name==name),k=document.createElement('canvas');k.width=o.w;k.height=o.h*(o.frames||1);o.draw(k.getContext('2d'));return k.toDataURL('image/png').split(',')[1]}
