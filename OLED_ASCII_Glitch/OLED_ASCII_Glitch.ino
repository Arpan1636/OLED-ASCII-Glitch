#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LittleFS.h>
Adafruit_SSD1306 oled(128,64,&Wire,-1);
WebServer server(80);
uint8_t pixels[8192]={0};
int brightness=180, interval=100, mode=0, threshold=110;
String chars="@#%*+=:.";
bool randomChars=false, fs=false;
unsigned long last=0;
const char page[] PROGMEM=R"HTML(<!doctype html><meta name=viewport content="width=device-width,initial-scale=1"><style>
body{background:radial-gradient(at top,#333,#090909 65%);color:white;font:16px system-ui;margin:20px}section{background:#ffffff10;border:1px solid #ffffff25;border-radius:22px;padding:20px;margin:12px 0}canvas{width:100%;image-rendering:pixelated;background:black;border-radius:10px}input,select,button{max-width:100%;accent-color:white;margin:8px 0}label{display:block}button{background:white;color:black;border:0;border-radius:20px;padding:12px 24px}small{color:#aaa}</style>
<h1>OLED ASCII</h1><section><canvas id="preview" width="128" height="64"></canvas><input id="photo" type="file" accept="image/*"><label>Zoom <input id="zoom" type="range" min="1" max="5" step=".1" value="1"></label><label>Horizontal crop <input id="x" type="range" min="-100" max="100" value="0"></label><label>Vertical crop <input id="y" type="range" min="-100" max="100" value="0"></label><button id="send">Save photo</button></section>
<section><label>Mode <select id="mode"><option value="0">Photo</option><option value="1">ASCII</option><option value="2">Glitch</option><option value="3">Matrix</option></select></label><label>Brightness <input id="bright" type="range" min="0" max="255" value="180"></label><label>Frame delay (ms) <input id="speed" type="range" min="30" max="1000" value="100"></label><label>Contrast threshold <input id="cut" type="range" min="0" max="255" value="110"></label><label>Custom characters <input id="chars" value="@#%*+=:."></label><label><input id="rnd" type="checkbox"> Random characters</label><button id="apply">Apply controls</button><p id="status"></p></section><small>Designed by Arpan Bariya</small>
<script>
const $=id=>document.getElementById(id), c=$('preview'), ctx=c.getContext('2d'), im=new Image();let ready=false, data=new Uint8Array(8192);
function draw(){if(!ready)return;let s=Math.max(128/im.width,64/im.height)*Number($('zoom').value),w=im.width*s,h=im.height*s;ctx.fillStyle='black';ctx.fillRect(0,0,128,64);ctx.drawImage(im,(128-w)/2+Number($('x').value)*(w-128)/200,(64-h)/2+Number($('y').value)*(h-64)/200,w,h);let p=ctx.getImageData(0,0,128,64);for(let i=0;i<8192;i++){data[i]=Math.round(.299*p.data[i*4]+.587*p.data[i*4+1]+.114*p.data[i*4+2]);let v=data[i]>=Number($('cut').value)?255:0;p.data[i*4]=p.data[i*4+1]=p.data[i*4+2]=v;}ctx.putImageData(p,0,0);}
$('photo').onchange=()=>{let f=$('photo').files[0];if(!f)return;let u=URL.createObjectURL(f);im.onload=()=>{ready=true;draw();URL.revokeObjectURL(u)};im.src=u};for(let id of ['zoom','x','y','cut'])$(id).oninput=draw;
$('send').onclick=async()=>{if(!ready)return;try{let hex=Array.from(data,v=>v.toString(16).padStart(2,'0')).join('');let r=await fetch('/photo',{method:'POST',body:new URLSearchParams({hex})});$('status').textContent=await r.text()}catch(e){$('status').textContent='Upload failed'}};
$('apply').onclick=async()=>{try{let r=await fetch('/settings',{method:'POST',body:new URLSearchParams({mode:$('mode').value,bright:$('bright').value,speed:$('speed').value,cut:$('cut').value,chars:$('chars').value,rnd:$('rnd').checked?'1':'0'})});$('status').textContent=await r.text()}catch(e){$('status').textContent='Connection failed'}};
</script>)HTML";
int nib(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;return -1;}
void render(){
oled.clearDisplay();oled.dim(false);oled.ssd1306_command(SSD1306_SETCONTRAST);oled.ssd1306_command(brightness);
if(mode==0||mode==2){for(int y=0;y<64;y++){int shift=mode==2&&random(10)<2?random(-9,10):0;for(int x=0;x<128;x++)if(pixels[y*128+x]>=threshold)oled.drawPixel((x+shift+128)%128,y,SSD1306_WHITE);}if(mode==2)oled.drawFastHLine(0,random(64),128,SSD1306_WHITE);}
else{oled.setTextSize(1);oled.setTextColor(SSD1306_WHITE);for(int y=0;y<64;y+=8)for(int x=0;x<126;x+=6){int sum=0;for(int j=0;j<8;j++)for(int i=0;i<6;i++)sum+=pixels[(y+j)*128+x+i];int v=sum/48;if(v<threshold)continue;int n=chars.length();int idx=(randomChars||mode==3)?random(n):map(v,0,255,n-1,0);oled.setCursor(x,y);oled.write(chars[idx]);}}
oled.display();}
void setup(){Wire.begin(3,4);if(!oled.begin(SSD1306_SWITCHCAPVCC,0x3C))while(true)delay(100);fs=LittleFS.begin(true);if(fs){File f=LittleFS.open("/photo.bin","r");if(f&&f.size()==sizeof(pixels))f.read(pixels,sizeof(pixels));f.close();}
WiFi.mode(WIFI_AP);WiFi.softAP("OLED-ASCII","oled12345");
server.on("/",HTTP_GET,[]{server.send_P(200,"text/html",page);});
server.on("/photo",HTTP_POST,[]{String h=server.arg("hex");if(h.length()!=16384){server.send(400,"text/plain","Invalid photo size");return;}for(int i=0;i<16384;i++)if(nib(h[i])<0){server.send(400,"text/plain","Invalid data");return;}for(int i=0;i<8192;i++)pixels[i]=(nib(h[i*2])<<4)|nib(h[i*2+1]);bool saved=false;if(fs){File f=LittleFS.open("/photo.bin","w");if(f){saved=f.write(pixels,sizeof(pixels))==sizeof(pixels);f.close();}}server.send(200,"text/plain",saved?"Photo saved":"Photo displayed; storage failed");});
server.on("/settings",HTTP_POST,[]{mode=constrain(server.arg("mode").toInt(),0,3);brightness=constrain(server.arg("bright").toInt(),0,255);interval=constrain(server.arg("speed").toInt(),30,1000);threshold=constrain(server.arg("cut").toInt(),0,255);String s=server.arg("chars");chars="";for(unsigned i=0;i<s.length()&&chars.length()<64;i++)if(s[i]>=32&&s[i]<=126)chars+=s[i];if(!chars.length())chars="@#";randomChars=server.arg("rnd")=="1";server.send(200,"text/plain","Controls applied");});server.begin();}
void loop(){server.handleClient();if(millis()-last>=(unsigned)interval){last=millis();render();}}
