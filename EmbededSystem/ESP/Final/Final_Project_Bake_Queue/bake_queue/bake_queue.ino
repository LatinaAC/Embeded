#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

// ---------- WiFi hotspot ----------
const char* AP_NAME = "SundayBakeClub";      // WiFi name customers join (no password)

// ---------- Pins ----------
#define TFT_CS      5
#define TFT_DC      15
#define BTN_PREP    32      // PREPARING   (button to GND)
#define BTN_DONE    33      // DONE/SERVING (button to GND)
#define BTN_UNDO    26      // UNDO / previous (button to GND)

// SPI speed for the TFT. The library default (40 MHz) is too fast for jumper wires
// and can make the screen go white. 20 MHz is still fast and much more stable.
#define TFT_SPI_HZ  20000000

const unsigned long ACTION_COOLDOWN = 300;   // ms: ignore button spam faster than this
#define BUZZER_PIN  25      // optional active buzzer

// ---------- Menu (edit names and prices here) ----------
// category = card on the phone page, sub = small label inside the card,
// name + option = what shows on the kitchen screen ("2x Classic Basque (Box of 3)")
struct MenuItem { const char* category; const char* sub; const char* name; const char* option; int price; };
MenuItem MENU[] = {
    {"Burnt Basque Cheesecake", "classic",  "Classic Basque",      "Box of 1",   69},
    {"Burnt Basque Cheesecake", "classic",  "Classic Basque",      "Box of 3",  199},
    {"Burnt Basque Cheesecake", "classic",  "Classic Basque",      "Box of 6",  379},
    {"Burnt Basque Cheesecake", "classic",  "Classic Basque",      "Box of 12", 749},
    {"Burnt Basque Cheesecake", "flavored", "Flavored Basque",     "Box of 1",   79},
    {"Burnt Basque Cheesecake", "flavored", "Flavored Basque",     "Box of 3",  219},
    {"Burnt Basque Cheesecake", "flavored", "Flavored Basque",     "Box of 6",  439},
    {"Burnt Basque Cheesecake", "flavored", "Flavored Basque",     "Box of 12", 869},
    {"Fudgy Brownies",          "",         "Brownies",            "Box of 6",  199},
    {"Fudgy Brownies",          "",         "Brownies",            "Box of 8",  259},
    {"Fudgy Brownies",          "",         "Brownies",            "Box of 16", 499},
    {"Red Velvet Crinkles",     "",         "Red Velvet Crinkles", "4 pcs",     100},
    {"Red Velvet Crinkles",     "",         "Red Velvet Crinkles", "8 pcs",     195},
    {"Cloud Cake",              "",         "Cloud Cake",          "1 cake",    229},
    {"Gift Set",                "",         "6in Basque Gift Set", "6 inch",    849},
};
const int MENU_COUNT = sizeof(MENU) / sizeof(MENU[0]);

// ---------- Orders ----------
enum OrderState : uint8_t { WAITING = 0, PREPARING = 1, SERVED = 2 };

struct Order {
    bool   used  = false;
    uint8_t state = WAITING;
    int    id    = 0;
    String name;
    String items;
    int    total = 0;
};
const int MAX_ORDERS = 30;
Order orders[MAX_ORDERS];
int nextSlot   = 0;
int nextId     = 1;
int nowServing = -1;

// Undo history: remembers what each button press changed
struct Action { int idx; uint8_t prevState; int prevServing; };
const int UNDO_MAX = 20;
Action undoList[UNDO_MAX];
int undoCount = 0;

// ---------- Hardware objects ----------
Adafruit_ILI9341 tft(TFT_CS, TFT_DC);
WebServer server(80);
DNSServer dns;

// ---------- Colors (TFT) ----------
// Sunday Bake Club colors: coral, maroon, cream, white
uint16_t C_BG, C_CORAL, C_MAROON, C_WHITE, C_BLUSH, C_INK, C_MUTED, C_LINE, C_AMBER;

int lastPhoneCount = -1;
unsigned long lastHeaderCheck = 0;


// =====================================================================
//                              WEB PAGE
// =====================================================================

const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>sunday bake club</title>
<style>
*{box-sizing:border-box;font-family:ui-rounded,"SF Pro Rounded","Nunito","Quicksand","Varela Round",system-ui,sans-serif}
body{margin:0;background:#FBF3EC;color:#46261F}
.script{font-family:"Snell Roundhand","Segoe Script","Brush Script MT","Dancing Script",cursive;font-weight:700}
header{background:#E0533F;color:#fff;padding:22px 18px 26px;text-align:center;border-radius:0 0 26px 26px}
.whisk{font-size:34px;line-height:1}
header h1{margin:6px 0 2px;font-size:28px;letter-spacing:.5px;font-weight:800;text-transform:lowercase}
header .loc{display:inline-block;margin-top:10px;background:#fff;color:#E0533F;border-radius:12px;padding:5px 12px;font-size:13px;font-weight:700}
header p{margin:8px 0 0;font-size:14px;opacity:.92}
main{padding:18px 16px 190px}
.title{color:#8B1E24;font-size:30px;text-align:center;margin:4px 0 18px}
.card{background:#fff;padding:14px 14px 10px;margin:0 4px 22px;box-shadow:0 2px 0 #EAD6CC,0 8px 18px rgba(139,30,36,.08);border-radius:4px}
.card:nth-child(odd){transform:rotate(-.8deg)}.card:nth-child(even){transform:rotate(.8deg)}
.top{display:flex;align-items:center;gap:12px;background:#FDE8E3;border-radius:2px;padding:14px;margin-bottom:10px}
.emoji{font-size:38px}
.top h2{margin:0;color:#E0533F;font-size:24px;line-height:1.1}
.top small{display:block;color:#8B6A60;font-size:13px;margin-top:3px}
.pill{display:inline-block;background:#8B1E24;color:#fff;border-radius:20px;padding:3px 12px;font-size:12px;font-weight:700;letter-spacing:.5px;margin:10px 0 2px;text-transform:uppercase}
.row{display:flex;align-items:center;justify-content:space-between;padding:9px 2px;border-bottom:1px dashed #F0DCD3}
.row:last-child{border-bottom:none}
.row b{font-size:15px}.row span{color:#E0533F;font-weight:700;margin-left:6px}
.qty{display:flex;align-items:center;gap:10px}
.qty button{width:32px;height:32px;border-radius:50%;border:none;background:#FDE8E3;color:#E0533F;font-size:20px;font-weight:700}
.qty button.plus{background:#E0533F;color:#fff}
.qty .n{min-width:14px;text-align:center;font-weight:800}
.bar{position:fixed;left:0;right:0;bottom:0;background:#fff;padding:12px 14px 16px;box-shadow:0 -6px 18px rgba(139,30,36,.08);border-radius:22px 22px 0 0}
.bar input{width:100%;padding:12px 14px;border-radius:14px;border:2px solid #F0DCD3;font-size:16px;margin-bottom:8px;outline:none}
.bar input:focus{border-color:#E0533F}
.go{width:100%;padding:14px;border:none;border-radius:30px;background:#E0533F;color:#fff;font-size:17px;font-weight:800;letter-spacing:.3px}
.err{color:#8B1E24;font-size:14px;min-height:18px;margin-bottom:4px;text-align:center}
.ticket{background:#fff;margin:26px 18px;padding:16px 16px 26px;text-align:center;transform:rotate(-1deg);box-shadow:0 2px 0 #EAD6CC,0 10px 22px rgba(139,30,36,.1);border-radius:4px}
.ticket .photo{background:#FDE8E3;padding:18px 10px;border-radius:2px}
.ticket .small{color:#8B6A60;font-size:14px}
.num{font-size:88px;font-weight:900;color:#8B1E24;margin:2px 0;line-height:1.05}
.state{font-size:19px;font-weight:800;margin-top:14px;color:#E0533F}
.ready{background:#E0533F;color:#fff;border-radius:16px;padding:18px;margin-top:14px}
.ready .state{color:#fff;margin:0 0 4px}
.again{margin-top:18px;background:none;border:2px solid #F0DCD3;padding:10px 20px;border-radius:30px;color:#8B1E24;font-weight:700}
footer{text-align:center;color:#B08A80;font-size:12px;margin-top:6px}
</style></head><body>
<header><div class="whisk">🧁</div><h1>sunday bake club</h1>
<div class="loc">Biñan, Laguna · Calamba, Laguna</div>
<p>order from your phone, we'll call your number</p></header>
<div id="app"><main><div class="title script">Today's Menu</div><div id="menu">loading menu...</div>
<footer>@sundaybakeclub.ph</footer></main>
<div class="bar"><div class="err" id="err"></div>
<input id="name" maxlength="12" placeholder="Your name"><button class="go" id="go" onclick="order()">Place order</button></div></div>
<script>
const EMOJI={"Burnt Basque Cheesecake":"🍰","Fudgy Brownies":"🍫","Red Velvet Crinkles":"🍪","Cloud Cake":"☁️","Gift Set":"🎁"};
const NOTE={"Burnt Basque Cheesecake":"our famous burnt basque","Red Velvet Crinkles":"with cream cheese filling","Cloud Cake":"by sunday bake club","Gift Set":"6 inch burnt basque cheesecake"};
let menu=[],qty=[],ticket=null;
try{ticket=localStorage.getItem('sbc_ticket')}catch(e){}
function peso(n){return '₱'+n}
function total(){return qty.reduce((s,q,i)=>s+q*menu[i].price,0)}
function render(){
  const cats=[];menu.forEach((m,i)=>{let c=cats.find(c=>c.name===m.cat);if(!c){c={name:m.cat,items:[]};cats.push(c)}c.items.push(i)});
  document.getElementById('menu').innerHTML=cats.map(c=>{
    let lastSub=null;
    const rows=c.items.map(i=>{const m=menu[i];let h='';
      if(m.sub&&m.sub!==lastSub){h+=`<div class="pill">${m.sub}</div>`;lastSub=m.sub}
      return h+`<div class="row"><div><b>${m.opt}</b><span>${peso(m.price)}</span></div>
      <div class="qty"><button onclick="add(${i},-1)">-</button><span class="n">${qty[i]}</span><button class="plus" onclick="add(${i},1)">+</button></div></div>`}).join('');
    return `<div class="card"><div class="top"><div class="emoji">${EMOJI[c.name]||'🥐'}</div><div><h2 class="script">${c.name}</h2>${NOTE[c.name]?`<small>${NOTE[c.name]}</small>`:''}</div></div>${rows}</div>`}).join('');
  document.getElementById('go').textContent=total()?`Place order · ${peso(total())}`:'Place order';
}
function add(i,d){qty[i]=Math.max(0,Math.min(9,qty[i]+d));document.getElementById('err').textContent='';render()}
function order(){
  const name=document.getElementById('name').value.trim(), err=document.getElementById('err');
  const items=qty.map((q,i)=>q?i+':'+q:'').filter(Boolean).join(',');
  if(!items){err.textContent='Add at least one item.';return}
  if(!name){err.textContent='Type your name so we can call you.';return}
  fetch('/order',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},
    body:'name='+encodeURIComponent(name)+'&items='+items})
  .then(r=>r.json()).then(d=>{
    if(d.error){err.textContent=d.error;return}
    ticket=String(d.id);try{localStorage.setItem('sbc_ticket',ticket)}catch(e){}
    showTicket(d);poll();
  }).catch(()=>err.textContent='Can\'t reach the bakery. Are you on the SundayBakeClub WiFi?');
}
function showTicket(d){
  document.getElementById('app').innerHTML=`<div class="ticket"><div class="photo"><div class="small">your order number</div>
   <div class="num">#${ticket}</div>${d&&d.items?`<div class="small">${d.items} · ${peso(d.total)}</div>`:''}</div>
   <div id="st" class="state">checking...</div>
   <button class="again" onclick="newOrder()">New order</button></div>
   <footer>thank you for ordering! · @sundaybakeclub.ph</footer>`;
}
function poll(){
  if(!ticket)return;
  fetch('/status?id='+ticket).then(r=>r.json()).then(s=>{
    const st=document.getElementById('st');if(!st)return;
    if(s.state==='ready'){
      if(st.className!=='ready'){
        st.className='ready';
        st.innerHTML='<div class="state">Your order is ready!</div><div>Please pick it up at the counter.</div>';
        if(navigator.vibrate)navigator.vibrate([300,150,300]);
      }
      setTimeout(poll,3000);
      return;
    }
    st.className='state';
    if(s.state==='preparing'){st.textContent='Your order is being prepared!'}
    else if(s.state==='waiting'){st.textContent=s.ahead==0?'You\'re next in line!':`${s.ahead} order${s.ahead>1?'s':''} ahead of you`}
    else{st.textContent='Order not found.'}
    setTimeout(poll,3000);
  }).catch(()=>setTimeout(poll,3000));
}
function newOrder(){ticket=null;try{localStorage.removeItem('sbc_ticket')}catch(e){}location.reload()}
fetch('/menu').then(r=>r.json()).then(m=>{menu=m;qty=m.map(()=>0);
  if(ticket){showTicket();poll()}else render()});
</script></body></html>
)rawliteral";


// =====================================================================
//                              HELPERS
// =====================================================================

int textWidth(Adafruit_GFX &g, const String &s)
{
    int16_t x1, y1; uint16_t w, h;
    g.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
    return w;
}

// Shorten text with ".." so it fits in maxW pixels (uses the current font)
String fitText(Adafruit_GFX &g, String s, int maxW)
{
    if (textWidth(g, s) <= maxW) return s;
    while (s.length() > 1 && textWidth(g, s + "..") > maxW) s.remove(s.length() - 1);
    return s + "..";
}

void beep(int times)
{
    for (int i = 0; i < times; i++) {
        digitalWrite(BUZZER_PIN, HIGH); delay(80);
        digitalWrite(BUZZER_PIN, LOW);  delay(80);
    }
}

// Indexes of the orders not served yet (waiting or preparing), oldest first
int getWaiting(int list[])
{
    int n = 0;
    for (int i = 0; i < MAX_ORDERS; i++)
        if (orders[i].used && orders[i].state != SERVED) list[n++] = i;
    for (int a = 1; a < n; a++) {                        // sort by order number
        int key = list[a], b = a - 1;
        while (b >= 0 && orders[list[b]].id > orders[key].id) { list[b + 1] = list[b]; b--; }
        list[b + 1] = key;
    }
    return n;
}

int findOrder(int id)
{
    for (int i = 0; i < MAX_ORDERS; i++)
        if (orders[i].used && orders[i].id == id) return i;
    return -1;
}


// =====================================================================
//                         TFT SCREEN (SPI)
//   top: NOW SERVING   |   middle: waiting orders   |   bottom: WiFi info
// =====================================================================

const int LIST_Y = 98;
const int SHOW_MAX = 3;          // orders that fit on the screen

void drawHeader(int waitingCount)
{
    tft.fillRect(0, 0, 320, 30, C_CORAL);
    tft.setFont(&FreeSansBold9pt7b);
    tft.setTextColor(C_WHITE);
    tft.setCursor(10, 20);
    tft.print("sunday bake club");

    String q = "queue: " + String(waitingCount);
    tft.setCursor(310 - textWidth(tft, q), 20);
    tft.print(q);
}

void drawNowServing()
{
    int y = 34;
    tft.fillRoundRect(6, y, 308, 58, 10, C_MAROON);

    tft.setFont(&FreeSansBold9pt7b);
    tft.setTextColor(C_BLUSH);
    tft.setCursor(16, y + 24);
    tft.print("NOW SERVING");

    tft.setFont(&FreeSans9pt7b);
    tft.setTextColor(C_WHITE);
    tft.setCursor(16, y + 46);
    int idx = nowServing > 0 ? findOrder(nowServing) : -1;
    if (idx >= 0) tft.print(fitText(tft, orders[idx].name + " - please pick up", 180));
    else          tft.print("waiting for orders");

    tft.setFont(&FreeSansBold24pt7b);
    tft.setTextColor(C_WHITE);
    String num = nowServing > 0 ? "#" + String(nowServing) : "--";
    tft.setCursor(304 - textWidth(tft, num), y + 48);
    tft.print(num);
}

String footerMsg = "";            // short message shown in the footer (e.g. after UNDO)
unsigned long footerMsgUntil = 0;

void drawFooter(int hidden)
{
    if (footerMsg.length() && millis() < footerMsgUntil) {
        tft.fillRect(0, 222, 320, 18, C_MAROON);
        tft.setFont();
        tft.setTextSize(1);
        tft.setTextColor(C_WHITE);
        tft.setCursor(8, 227);
        tft.print(footerMsg);
        return;
    }
    tft.fillRect(0, 222, 320, 18, C_CORAL);
    tft.setFont();                       // small built-in font
    tft.setTextSize(1);
    tft.setTextColor(C_WHITE);
    tft.setCursor(8, 227);
    tft.print("WiFi: ");
    tft.print(AP_NAME);
    tft.print("  Phones: ");
    tft.print(WiFi.softAPgetStationNum());
    tft.setCursor(220, 227);
    if (hidden > 0) { tft.print("+"); tft.print(hidden); tft.print(" more"); }
    else              tft.print("PREP/DONE/UNDO");
}

void drawScreen()
{
    int list[MAX_ORDERS];
    int n = getWaiting(list);

    tft.fillScreen(C_BG);
    drawHeader(n);
    drawNowServing();

    if (n == 0) {
        tft.setFont(&FreeSansBold9pt7b);
        tft.setTextColor(C_MAROON);
        String t = "no orders yet";
        tft.setCursor((320 - textWidth(tft, t)) / 2, 135);
        tft.print(t);

        tft.setFont(&FreeSans9pt7b);
        tft.setTextColor(C_MUTED);
        t = "Join WiFi: " + String(AP_NAME);
        tft.setCursor((320 - textWidth(tft, t)) / 2, 165);
        tft.print(t);
        t = "then open 192.168.4.1";
        tft.setCursor((320 - textWidth(tft, t)) / 2, 188);
        tft.print(t);
        drawFooter(0);
        return;
    }

    int shown = min(n, SHOW_MAX);
    for (int i = 0; i < shown; i++) {
        Order &o = orders[list[i]];
        int y = LIST_Y + i * 41;

        bool preparing = o.state == PREPARING;
        bool isNext    = (i == 0 && !preparing);
        bool marked    = preparing || isNext;
        uint16_t accent = preparing ? C_AMBER : C_CORAL;

        tft.fillRoundRect(6, y, 308, 38, 8, C_WHITE);
        tft.drawRoundRect(6, y, 308, 38, 8, marked ? accent : C_LINE);
        if (marked) tft.drawRoundRect(7, y + 1, 306, 36, 7, accent);

        tft.setFont(&FreeSansBold9pt7b);
        tft.setTextColor(marked ? accent : C_INK);
        tft.setCursor(14, y + 16);
        tft.print("#" + String(o.id) + "  " + o.name);

        String price = "P" + String(o.total);
        if (preparing)   price = "PREPARING  " + price;
        else if (isNext) price = "NEXT  " + price;
        tft.setTextColor(marked ? accent : C_MUTED);
        tft.setCursor(306 - textWidth(tft, price), y + 16);
        tft.print(price);

        tft.setFont(&FreeSans9pt7b);
        tft.setTextColor(C_INK);
        tft.setCursor(14, y + 33);
        tft.print(fitText(tft, o.items, 290));
    }
    drawFooter(n - shown);
}

// Blink the NOW SERVING box when a number is called
void flashScreen()
{
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 3; k++) tft.drawRoundRect(6 + k, 34 + k, 308 - 2 * k, 58 - 2 * k, 10, C_WHITE);
        delay(120);
        for (int k = 0; k < 3; k++) tft.drawRoundRect(6 + k, 34 + k, 308 - 2 * k, 58 - 2 * k, 10, C_MAROON);
        delay(120);
    }
}

// Start the TFT again and redraw everything (fixes a white screen)
void restartScreen()
{
    tft.begin(TFT_SPI_HZ);
    tft.setRotation(1);
    drawScreen();
    Serial.println("Screen restarted.");
}


// =====================================================================
//                          ORDER ACTIONS
// =====================================================================

void rememberAction(int idx)
{
    if (undoCount == UNDO_MAX) {                         // full: forget the oldest
        for (int i = 1; i < UNDO_MAX; i++) undoList[i - 1] = undoList[i];
        undoCount--;
    }
    undoList[undoCount++] = { idx, orders[idx].state, nowServing };
}

void markReady(int idx)
{
    rememberAction(idx);
    Order &o = orders[idx];
    o.state = SERVED;
    nowServing = o.id;
    Serial.printf("NOW SERVING #%d %s\n", o.id, o.name.c_str());

    drawScreen();
    beep(2);
    flashScreen();
}

// PREPARING button: start the oldest order that is still waiting
void startPreparing()
{
    int list[MAX_ORDERS];
    int n = getWaiting(list);
    for (int i = 0; i < n; i++) {
        Order &o = orders[list[i]];
        if (o.state == WAITING) {
            rememberAction(list[i]);
            o.state = PREPARING;
            Serial.printf("PREPARING #%d %s\n", o.id, o.name.c_str());
            drawScreen();
            beep(1);
            return;
        }
    }
    Serial.println("No waiting orders to prepare.");
}

// DONE/SERVING button: the oldest order being prepared is ready
// (if nothing is being prepared, the oldest waiting order is served directly)
void serveNext()
{
    int list[MAX_ORDERS];
    int n = getWaiting(list);
    if (n == 0) {
        Serial.println("No orders to serve.");
        return;
    }
    for (int i = 0; i < n; i++) {
        if (orders[list[i]].state == PREPARING) { markReady(list[i]); return; }
    }
    markReady(list[0]);
}

// A specific order is ready ("READY 5"), e.g. a small order finished early
void serveId(int id)
{
    int idx = findOrder(id);
    if (idx < 0)                          Serial.printf("Order #%d not found.\n", id);
    else if (orders[idx].state == SERVED) Serial.printf("Order #%d is already served.\n", id);
    else                                  markReady(idx);
}

// UNDO button: go back one step (wrong button, wrong order...)
void undoLast()
{
    if (undoCount == 0) {
        Serial.println("Nothing to undo.");
        footerMsg = "Nothing to undo";
        footerMsgUntil = millis() + 2000;
        int list[MAX_ORDERS];
        int n = getWaiting(list);
        drawFooter(n - min(n, SHOW_MAX));
        return;
    }
    Action a = undoList[--undoCount];
    Order &o = orders[a.idx];
    o.state = a.prevState;
    nowServing = a.prevServing;

    const char* names[] = {"WAITING", "PREPARING", "SERVED"};
    Serial.printf("UNDO: #%d is back to %s\n", o.id, names[o.state]);

    footerMsg = "UNDO: #" + String(o.id) + " is back to " + names[o.state];
    footerMsgUntil = millis() + 2500;
    drawScreen();
    beep(1);
}

void printMenu()
{
    Serial.println("MENU:");
    for (int i = 0; i < MENU_COUNT; i++)
        Serial.printf("  %2d. %-20s %-10s P%d\n", i + 1, MENU[i].name, MENU[i].option, MENU[i].price);
}

void printHelp()
{
    Serial.println("Commands: PREP, NEXT, UNDO, READY <number>, LIST, MENU, CLEAR, REDRAW");
}

void listOrders()
{
    int list[MAX_ORDERS];
    int n = getWaiting(list);
    Serial.printf("%d order(s) in the queue. Now serving: %d\n", n, nowServing);
    for (int i = 0; i < n; i++) {
        Order &o = orders[list[i]];
        Serial.printf("  #%d %s [%s] - %s (P%d)\n", o.id, o.name.c_str(),
                      o.state == PREPARING ? "PREPARING" : "WAITING", o.items.c_str(), o.total);
    }
}

void clearOrders()
{
    for (int i = 0; i < MAX_ORDERS; i++) orders[i] = Order();
    nextSlot = 0;
    nextId = 1;
    nowServing = -1;
    undoCount = 0;
    Serial.println("All orders cleared.");
    drawScreen();
}


// =====================================================================
//                       WEB SERVER (WiFi)
// =====================================================================

void handleRoot()
{
    server.send_P(200, "text/html", PAGE);
}

void handleMenu()
{
    String json = "[";
    for (int i = 0; i < MENU_COUNT; i++) {
        if (i) json += ",";
        json += "{\"cat\":\"" + String(MENU[i].category) + "\",\"sub\":\"" + String(MENU[i].sub) +
                "\",\"name\":\"" + String(MENU[i].name) + "\",\"opt\":\"" + String(MENU[i].option) +
                "\",\"price\":" + String(MENU[i].price) + "}";
    }
    json += "]";
    server.send(200, "application/json", json);
}

void sendError(const String &msg)
{
    server.send(200, "application/json", "{\"error\":\"" + msg + "\"}");
}

void handleOrder()
{
    // Name: letters, numbers and spaces only, max 12 characters
    String raw = server.arg("name");
    String name;
    for (unsigned int i = 0; i < raw.length() && name.length() < 12; i++) {
        char c = raw[i];
        if (isalnum(c) || c == ' ') name += c;
    }
    name.trim();
    if (name.length() == 0) { sendError("Type your name so we can call you."); return; }

    // Items come as "index:qty,index:qty", e.g. "0:2,3:1"
    String itemsArg = server.arg("items") + ",";
    String itemsText;
    int total = 0, count = 0, start = 0;

    while (start < (int)itemsArg.length()) {
        int comma = itemsArg.indexOf(',', start);
        String part = itemsArg.substring(start, comma);
        start = comma + 1;

        int colon = part.indexOf(':');
        if (colon < 0) continue;
        int idx = part.substring(0, colon).toInt();
        int qty = part.substring(colon + 1).toInt();
        if (idx < 0 || idx >= MENU_COUNT || qty < 1 || qty > 9) continue;

        if (itemsText.length()) itemsText += ", ";
        itemsText += String(qty) + "x " + MENU[idx].name + " (" + MENU[idx].option + ")";
        total += qty * MENU[idx].price;
        count += qty;
    }
    if (count == 0)  { sendError("Add at least one item."); return; }
    if (count > 20)  { sendError("Max 20 items per order."); return; }

    Order &o = orders[nextSlot];
    o.used  = true;
    o.state = WAITING;
    o.id    = nextId++;
    o.name  = name;
    o.items = itemsText;
    o.total = total;
    nextSlot = (nextSlot + 1) % MAX_ORDERS;

    int list[MAX_ORDERS];
    int ahead = getWaiting(list) - 1;

    Serial.printf("NEW ORDER #%d %s - %s (P%d)\n", o.id, name.c_str(), itemsText.c_str(), total);

    server.send(200, "application/json",
                "{\"id\":" + String(o.id) + ",\"ahead\":" + String(ahead) +
                ",\"total\":" + String(total) + ",\"items\":\"" + itemsText + "\"}");

    drawScreen();
    beep(1);
}

void handleStatus()
{
    int id = server.arg("id").toInt();
    int idx = findOrder(id);

    if (idx < 0) {
        server.send(200, "application/json", "{\"state\":\"unknown\"}");
        return;
    }
    if (orders[idx].state == SERVED) {
        server.send(200, "application/json", "{\"state\":\"ready\",\"serving\":" + String(nowServing) + "}");
        return;
    }
    int list[MAX_ORDERS];
    int n = getWaiting(list), ahead = 0;
    for (int i = 0; i < n; i++) if (orders[list[i]].id < id) ahead++;
    String st = orders[idx].state == PREPARING ? "preparing" : "waiting";
    server.send(200, "application/json",
                "{\"state\":\"" + st + "\",\"ahead\":" + String(ahead) + ",\"serving\":" + String(nowServing) + "}");
}

// Any other address (phones checking for internet) -> send them to the order page
void handleRedirect()
{
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, "text/plain", "");
}


// =====================================================================
//                          BUTTONS
// =====================================================================

// True once each time the button is pressed (with 50 ms debounce)
bool buttonPressed(int n, int pin)
{
    static bool lastState[3] = {HIGH, HIGH, HIGH};
    static unsigned long lastChange[3] = {0, 0, 0};

    bool state = digitalRead(pin);
    if (state != lastState[n] && millis() - lastChange[n] > 50) {
        lastChange[n] = millis();
        lastState[n] = state;
        return state == LOW;
    }
    return false;
}


// =====================================================================
//                          SETUP / LOOP
// =====================================================================

void setup()
{
    Serial.begin(115200);
    delay(300);

    pinMode(BTN_PREP, INPUT_PULLUP);
    pinMode(BTN_DONE, INPUT_PULLUP);
    pinMode(BTN_UNDO, INPUT_PULLUP);
    pinMode(BUZZER_PIN, OUTPUT);

    // TFT (SPI)
    tft.begin(TFT_SPI_HZ);
    tft.setRotation(1);   // landscape 320 x 240
    C_BG     = tft.color565(251, 243, 236);  // cream
    C_CORAL  = tft.color565(224, 83, 63);    // brand coral red
    C_MAROON = tft.color565(139, 30, 36);    // dark red
    C_WHITE  = tft.color565(255, 255, 255);
    C_BLUSH  = tft.color565(255, 214, 205);  // light pink text on red
    C_INK    = tft.color565(70, 38, 32);     // dark brown text
    C_MUTED  = tft.color565(160, 120, 110);
    C_LINE   = tft.color565(238, 214, 204);
    C_AMBER  = tft.color565(214, 128, 20);

    // WiFi hotspot + web server
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_NAME);
    dns.start(53, "*", WiFi.softAPIP());     // makes the order page pop up on phones

    server.on("/", handleRoot);
    server.on("/menu", handleMenu);
    server.on("/order", HTTP_POST, handleOrder);
    server.on("/status", handleStatus);
    server.onNotFound(handleRedirect);
    server.begin();

    Serial.println("=== BAKE QUEUE READY ===");
    Serial.printf("WiFi: %s   Page: http://%s\n", AP_NAME, WiFi.softAPIP().toString().c_str());
    printHelp();

    drawScreen();
}

void loop()
{
    dns.processNextRequest();
    server.handleClient();

    // Buttons (always read all 3 so their debounce state stays correct)
    static unsigned long lastAction = 0;
    static int  burst = 0;
    static bool needRestart = false;

    bool prep = buttonPressed(0, BTN_PREP);
    bool done = buttonPressed(1, BTN_DONE);
    bool undo = buttonPressed(2, BTN_UNDO);

    if (prep) Serial.println("[BUTTON] PREPARING pressed");
    if (done) Serial.println("[BUTTON] DONE/SERVING pressed");
    if (undo) Serial.println("[BUTTON] UNDO pressed");

    if ((prep || done || undo) && millis() - lastAction >= ACTION_COOLDOWN) {
        burst = (millis() - lastAction < 3000) ? burst + 1 : 1;   // presses close together
        lastAction = millis();
        if (burst >= 4) needRestart = true;                       // button spam detected

        if (prep)      startPreparing();
        else if (done) serveNext();
        else           undoLast();
    }

    // Footer message time is over -> show the normal footer again
    if (footerMsgUntil && millis() >= footerMsgUntil) {
        footerMsgUntil = 0;
        int list[MAX_ORDERS];
        int n = getWaiting(list);
        drawFooter(n - min(n, SHOW_MAX));
    }

    // After spam stops, restart the screen once so it can't stay white
    if (needRestart && millis() - lastAction > 800) {
        needRestart = false;
        burst = 0;
        restartScreen();
    }

    // Serial Monitor commands (owner console)
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');   // read until Enter
        cmd.trim();
        cmd.toUpperCase();
        if (cmd == "PREP")                 startPreparing();
        else if (cmd == "NEXT")            serveNext();
        else if (cmd == "UNDO")            undoLast();
        else if (cmd.startsWith("READY"))  serveId(cmd.substring(5).toInt());
        else if (cmd == "LIST")            listOrders();
        else if (cmd == "MENU")            printMenu();
        else if (cmd == "CLEAR")           clearOrders();
        else if (cmd == "REDRAW")          restartScreen();
        else if (cmd.length())             printHelp();
    }

    // Update the "Phones:" count on the kitchen screen when someone joins/leaves
    if (millis() - lastHeaderCheck > 2000) {
        lastHeaderCheck = millis();
        int phones = WiFi.softAPgetStationNum();
        if (phones != lastPhoneCount) {
            lastPhoneCount = phones;
            int list[MAX_ORDERS];
            int n = getWaiting(list);
            drawFooter(n - min(n, SHOW_MAX));
        }
    }
}
