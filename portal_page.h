// ============================================================
//  portal_page.h  —  Kurulum Portali Arayüzü (tek sayfa, gömülü)
//
//  Sayfa PROGMEM'de tutulur; RAM'e kopyalanmadan doğrudan flash'tan
//  gönderilir (server.send_P). Dış bağımlılık YOKTUR — telefon kurulum
//  sırasında internete çıkamadığı için CDN'den font/CSS/JS çekilemez,
//  her şey bu dosyanın içindedir.
//
//  Sayfanın konuştuğu uçlar (portal.cpp):
//    GET  /api/agler   → {"durum":"tarama"} | {"durum":"tamam","aglar":[...]}
//    POST /api/kaydet  → {"ok":true} | {"ok":false,"hata":"..."}
// ============================================================
#ifndef PORTAL_PAGE_H
#define PORTAL_PAGE_H

#include <Arduino.h>

static const char PORTAL_HTML[] PROGMEM = R"HTMLSAYFA(<!doctype html>
<html lang="tr">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Personel Takip — Kurulum</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:#0b1220;
     color:#e2e8f0;min-height:100vh;display:flex;align-items:center;justify-content:center;padding:16px}
.kart{width:100%;max-width:440px;background:#141f36;border:1px solid #24344f;
      border-radius:18px;padding:22px 20px 20px;box-shadow:0 18px 40px rgba(0,0,0,.45)}
h1{font-size:19px;letter-spacing:.2px}
.alt{color:#8da2c0;font-size:13px;margin-top:3px}
.rozet{display:inline-block;background:#0e2a22;color:#4ade80;border:1px solid #1c4b3a;
       font-size:11px;padding:3px 9px;border-radius:99px;margin-bottom:12px}
.adimlar{display:flex;gap:6px;margin:18px 0 16px}
.adimlar div{flex:1;height:4px;border-radius:99px;background:#24344f;transition:.25s}
.adimlar div.aktif{background:#38bdf8}
h2{font-size:15px;margin-bottom:12px;color:#f1f5f9}
label{display:block;font-size:12px;color:#8da2c0;margin:14px 0 5px}
input{width:100%;background:#0b1220;border:1px solid #2b3d5c;border-radius:10px;
      padding:12px;color:#e2e8f0;font-size:15px;outline:none}
input:focus{border-color:#38bdf8}
.ipucu{font-size:11px;color:#64748b;margin-top:5px;line-height:1.45}
button{width:100%;border:0;border-radius:11px;padding:13px;font-size:15px;font-weight:600;
       cursor:pointer;margin-top:16px;background:#38bdf8;color:#062033}
button:disabled{opacity:.5;cursor:default}
button.ikincil{background:#1e2b45;color:#c7d5ea;margin-top:9px}
.satirlar{display:flex;gap:9px}
.satirlar button{margin-top:16px}
.liste{border:1px solid #24344f;border-radius:12px;overflow:hidden;max-height:236px;overflow-y:auto}
.ag{display:flex;align-items:center;gap:10px;padding:12px 13px;cursor:pointer;
    border-bottom:1px solid #1c2940}
.ag:last-child{border-bottom:0}
.ag:hover,.ag.secili{background:#1b2a44}
.ag .ad{flex:1;font-size:14px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.ag .kilit{font-size:12px;color:#8da2c0}
.cubuk{display:flex;align-items:flex-end;gap:2px;height:14px}
.cubuk i{width:3px;background:#2b3d5c;border-radius:1px}
.cubuk i:nth-child(1){height:4px}.cubuk i:nth-child(2){height:7px}
.cubuk i:nth-child(3){height:10px}.cubuk i:nth-child(4){height:14px}
.cubuk i.dolu{background:#4ade80}
.bos{padding:20px;text-align:center;color:#64748b;font-size:13px}
.hata{background:#2c1418;border:1px solid #5d2230;color:#fca5a5;font-size:13px;
      padding:11px;border-radius:10px;margin-top:14px}
.bitti{text-align:center;padding:14px 0}
.bitti .tik{font-size:42px}
.bitti h2{margin:10px 0 8px}
.bitti p{color:#8da2c0;font-size:13px;line-height:1.6}
.gizli{display:none}
.kutu{display:flex;align-items:center;gap:7px;margin-top:9px;font-size:12px;color:#8da2c0}
.kutu input{width:auto}
</style>
</head>
<body>
<div class="kart">
  <div class="rozet">İLK KURULUM</div>
  <h1>Personel Takip Sistemi</h1>
  <p class="alt">Cihazı ağınıza ve sunucunuza bağlayın.</p>

  <div class="adimlar"><div id="c1" class="aktif"></div><div id="c2"></div><div id="c3"></div></div>

  <!-- ADIM 1 — Wi-Fi -->
  <section id="s1">
    <h2>1 · Wi-Fi ağını seçin</h2>
    <div id="liste" class="liste"><div class="bos">Ağlar taranıyor…</div></div>
    <button id="btnTara" class="ikincil">Yeniden tara</button>

    <label for="ssid">Ağ adı (SSID)</label>
    <input id="ssid" autocapitalize="off" autocorrect="off" spellcheck="false"
           placeholder="Listeden seçin veya elle yazın">
    <p class="ipucu">ESP32 yalnızca 2.4 GHz ağlara bağlanır; 5 GHz ağlar listede görünmez.</p>

    <label for="sifre">Wi-Fi şifresi</label>
    <input id="sifre" type="password" placeholder="Şifresiz ağ için boş bırakın">
    <div class="kutu"><input type="checkbox" id="gster"><label for="gster"
         style="margin:0;color:#8da2c0">Şifreyi göster</label></div>

    <div id="hata1" class="hata gizli"></div>
    <button id="btnIleri">Devam</button>
  </section>

  <!-- ADIM 2 — Sunucu -->
  <section id="s2" class="gizli">
    <h2>2 · Sunucu bilgileri</h2>

    <label for="sunucu">Sunucu adresi</label>
    <input id="sunucu" autocapitalize="off" autocorrect="off" spellcheck="false"
           placeholder="http://192.168.1.50:3100">
    <p class="ipucu">PC uygulamanızın adresi ve portu. Sonda “/” olmasın.
       Yerel ağda <b>http://</b> önerilir — https ESP32'de her isteğe 1–3 sn ekler.</p>

    <label for="anahtar">API anahtarı</label>
    <input id="anahtar" autocapitalize="off" autocorrect="off" spellcheck="false"
           placeholder="PC uygulamanızdaki X-API-Key">
    <p class="ipucu">PC uygulamanızda tanımlı anahtarla <b>birebir aynı</b> olmalı.</p>

    <div id="hata2" class="hata gizli"></div>
    <div class="satirlar">
      <button id="btnGeri" class="ikincil" style="margin-top:16px">Geri</button>
      <button id="btnKaydet">Kaydet ve başlat</button>
    </div>
  </section>

  <!-- ADIM 3 — Bitti -->
  <section id="s3" class="gizli">
    <div class="bitti">
      <div class="tik">✅</div>
      <h2>Kurulum tamamlandı</h2>
      <p>Cihaz yeniden başlıyor ve <b id="ozetAg"></b> ağına bağlanmayı deneyecek.<br><br>
         <b>LED'ler tamamen sönerse</b> her şey yolunda demektir.<br>
         Kırmızı yanıp sönmeye devam ederse bilgiler hatalı olabilir —
         kırmızı/yeşil dönüşümlü yanıyorsa cihaz kurulum moduna geri dönmüştür,
         bu sayfaya tekrar bağlanıp bilgileri düzeltin.</p>
    </div>
  </section>
</div>

<script>
var G=function(i){return document.getElementById(i)};
var taramaZamani=null;

function adim(n){
  G('s1').classList.toggle('gizli',n!==1);
  G('s2').classList.toggle('gizli',n!==2);
  G('s3').classList.toggle('gizli',n!==3);
  G('c1').classList.toggle('aktif',n>=1);
  G('c2').classList.toggle('aktif',n>=2);
  G('c3').classList.toggle('aktif',n>=3);
  window.scrollTo(0,0);
}
function goster(id,mesaj){
  var e=G(id);
  if(!mesaj){e.classList.add('gizli');return}
  e.textContent=mesaj;e.classList.remove('gizli');
}
function cubuklar(rssi){
  var n = rssi>=-55?4 : rssi>=-65?3 : rssi>=-75?2 : 1, h='';
  for(var i=1;i<=4;i++) h+='<i class="'+(i<=n?'dolu':'')+'"></i>';
  return '<span class="cubuk">'+h+'</span>';
}
function kacisli(s){
  return s.replace(/[&<>"]/g,function(c){
    return {'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]});
}
function listeCiz(aglar){
  var l=G('liste');
  if(!aglar.length){l.innerHTML='<div class="bos">Ağ bulunamadı. Cihazı yönlendiriciye yaklaştırıp tekrar tarayın.</div>';return}
  l.innerHTML=aglar.map(function(a){
    return '<div class="ag" data-ssid="'+kacisli(a.ad)+'">'+
           cubuklar(a.guc)+'<span class="ad">'+kacisli(a.ad)+'</span>'+
           '<span class="kilit">'+(a.sifreli?'🔒':'açık')+'</span></div>';
  }).join('');
  Array.prototype.forEach.call(l.querySelectorAll('.ag'),function(d){
    d.onclick=function(){
      Array.prototype.forEach.call(l.querySelectorAll('.ag'),function(x){x.classList.remove('secili')});
      d.classList.add('secili');
      G('ssid').value=d.getAttribute('data-ssid');
      G('sifre').focus();
    };
  });
}
function tara(){
  G('btnTara').disabled=true;
  fetch('/api/agler').then(function(r){return r.json()}).then(function(j){
    if(j.durum==='tarama'){
      G('liste').innerHTML='<div class="bos">Ağlar taranıyor…</div>';
      clearTimeout(taramaZamani);
      taramaZamani=setTimeout(tara,1200);
      return;
    }
    G('btnTara').disabled=false;
    listeCiz(j.aglar||[]);
  }).catch(function(){
    G('btnTara').disabled=false;
    G('liste').innerHTML='<div class="bos">Tarama başarısız. Tekrar deneyin.</div>';
  });
}

G('btnTara').onclick=tara;
G('gster').onchange=function(){G('sifre').type=this.checked?'text':'password'};

G('btnIleri').onclick=function(){
  if(!G('ssid').value.trim()){goster('hata1','Bir ağ seçin veya ağ adını yazın.');return}
  goster('hata1','');
  adim(2);
};
G('btnGeri').onclick=function(){adim(1)};

G('btnKaydet').onclick=function(){
  var sunucu=G('sunucu').value.trim(), anahtar=G('anahtar').value.trim();
  if(!sunucu){goster('hata2','Sunucu adresini yazın.');return}
  if(!anahtar){goster('hata2','API anahtarını yazın.');return}
  goster('hata2','');
  this.disabled=true; this.textContent='Kaydediliyor…';
  var b=new URLSearchParams();
  b.append('ssid',G('ssid').value.trim());
  b.append('sifre',G('sifre').value);
  b.append('sunucu',sunucu);
  b.append('anahtar',anahtar);
  var btn=this;
  fetch('/api/kaydet',{method:'POST',body:b}).then(function(r){return r.json()}).then(function(j){
    if(!j.ok){
      btn.disabled=false; btn.textContent='Kaydet ve başlat';
      goster('hata2',j.hata||'Kayıt başarısız.');
      return;
    }
    G('ozetAg').textContent=G('ssid').value.trim();
    adim(3);
  }).catch(function(){
    btn.disabled=false; btn.textContent='Kaydet ve başlat';
    goster('hata2','Cihaza ulaşılamadı. Wi-Fi bağlantınızı kontrol edip tekrar deneyin.');
  });
};

tara();
</script>
</body>
</html>
)HTMLSAYFA";

#endif // PORTAL_PAGE_H
