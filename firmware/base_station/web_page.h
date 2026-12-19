// The settings page served at http://noteflare.local (or http://192.168.4.1 on the setup hotspot).
// Every input whose id matches a key in settings.h and has class "live" saves itself when changed.
// docs/mock_base_server.py serves this same page with a fake base, for working on it without hardware.
// Written for captive-portal mini browsers too: no confirm()/prompt(), no :has(), no datalist.
#pragma once

const char WEB_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang=en><head><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1">
<title>NoteFlare</title>
<style>
:root{color-scheme:dark;--bg:#101114;--card:#1b1d22;--field:#262930;--line:#3a3e47;--text:#ececf0;--dim:#b3b5be;--accent:#2f63d0;--focus:#8fb0ff;--warn:#f2b441;--ok:#48c78e;--bad:#ff8a8a;--onbg:#7a1f1f;--logo:linear-gradient(90deg,#ff4f7b,#ffb84f,#4fe0a5,#4fa3ff,#b06bff)}
@media(prefers-color-scheme:light){:root{color-scheme:light;--bg:#f2f3f6;--card:#fff;--field:#fff;--line:#b9bcc5;--text:#16171a;--dim:#4a4d56;--accent:#2457c5;--focus:#1d4fd8;--warn:#8a5300;--ok:#1a7a46;--bad:#b3261e;--onbg:#b3261e;--logo:linear-gradient(90deg,#c8174a,#b25e00,#0d8a5a,#1d63c9,#7a2fd0)}}
*{box-sizing:border-box;scroll-margin-top:72px}[hidden]{display:none!important}
body{font:16px/1.45 system-ui,-apple-system,sans-serif;margin:0;background:var(--bg);color:var(--text)}
main{max-width:620px;margin:auto;padding:0 16px 56px}
header{padding:0 0 8px;border-bottom:1px solid var(--line)}
.top{position:sticky;top:0;z-index:2;background:var(--bg);display:flex;align-items:center;gap:8px;padding:8px 0 6px}
h1{font-size:20px;margin:0;flex:1}h1 small{font-weight:400;color:var(--dim);font-size:13px}
h2{font-size:16px;margin:0;flex:1}
canvas{width:100%;height:26px;display:block;border-radius:4px;background:#000}
.logo b{background:var(--logo);-webkit-background-clip:text;background-clip:text;color:transparent}
.chips{display:flex;flex-wrap:wrap;gap:6px;margin-top:8px;font-size:13.5px}
.chip{background:var(--card);border:1px solid var(--line);border-radius:999px;padding:3px 10px;color:var(--dim);text-decoration:none}
.chip b{color:var(--text);font-weight:600}.chip.warn{color:var(--warn);border-color:var(--warn)}.chip.warn b{color:var(--warn)}.chip.ok b{color:var(--ok)}
a.chip{border-style:dashed}
#offline{margin:8px 0 0;padding:8px 12px;border:2px solid var(--bad);border-radius:8px;color:var(--text);font-size:14.5px}
#lockbar{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin-top:8px}#lockbar input{flex:1 1 120px;min-width:0}
section{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:4px 14px;margin:14px 0}
details>summary{cursor:pointer;list-style:none;display:flex;gap:10px;align-items:center;min-height:48px}
details>summary::-webkit-details-marker{display:none}
details>summary::after{content:"\25B8";color:var(--dim);font-size:18px}details[open]>summary::after{content:"\25BE"}
.sum{color:var(--dim);font-size:14px;text-align:right}
label{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:6px 12px;margin:10px 0;min-height:44px}
label>span:first-child{flex:1 1 150px}
.sub{display:block;color:var(--dim);font-size:13.5px}
input,select,button{font:inherit;color:var(--text);background:var(--field);border:1px solid var(--line);border-radius:8px;padding:8px 10px}
input[type=number]{width:96px}input[type=text],input[type=password],select{flex:1 1 180px;min-width:0}
input[type=checkbox]{width:26px;height:26px;accent-color:var(--accent)}
input[type=color]{width:60px;height:44px;padding:2px}
.range{display:flex;align-items:center;gap:8px}.range input{width:170px;max-width:42vw;accent-color:var(--accent);padding:8px 0}
.range output{min-width:54px;text-align:right;color:var(--dim);font-size:14px}
button{cursor:pointer;min-height:44px}button:hover{border-color:var(--dim)}button:active{transform:translateY(1px)}button:disabled{cursor:default;opacity:.45}
:focus-visible{outline:3px solid var(--focus);outline-offset:2px}
.saved{outline:2px solid var(--ok);outline-offset:2px}
button.primary{background:var(--accent);border-color:var(--accent);color:#fff}
button.danger{color:var(--bad);border-color:var(--bad)}button.on{background:var(--onbg);color:#fff;border-color:var(--onbg)}
button.armed{border:2px solid var(--warn);color:var(--warn);background:var(--field)}
.small{padding:4px 12px;font-size:14.5px}
.row{display:flex;gap:8px;flex-wrap:wrap;margin:8px 0}
.modes{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin:6px 0}
.modes button{padding:10px 4px;line-height:1.25}.modes button small{display:block;color:var(--dim);font-size:13px}
.modes button.on{background:var(--accent);border-color:var(--accent);color:#fff}.modes button.on small{color:#e3ebff}
.modes button.on::before{content:"\2713  "}
.hint{color:var(--dim);font-size:13.5px;margin:6px 0 10px}ul.hint{padding-left:18px}
progress{width:100%;height:14px}h3{font-size:16px;margin:14px 0 4px}
.list button{display:block;width:100%;text-align:left;margin:5px 0}
.dr{display:grid;grid-template-columns:repeat(auto-fill,minmax(46px,1fr));gap:4px;margin:4px 0 10px}
.dr label{flex-direction:column;justify-content:center;gap:2px;margin:0;min-height:58px;font-size:13.5px;color:var(--dim);border:1px solid var(--line);border-radius:8px}
.maprow{display:flex;align-items:center;gap:8px;margin:6px 0}.maprow span{flex:1}.maprow small{color:var(--dim);display:block;font-size:13.5px}.maprow button{padding:4px 12px}
.glist{list-style:none;padding:0;margin:6px 0;display:grid;grid-template-columns:repeat(auto-fill,minmax(94px,1fr));gap:6px}
.glist li{border:1px solid var(--line);border-radius:8px;padding:5px 7px;background:var(--field);font-size:15px}
.glist li.low{border:2px solid var(--warn)}
.glist li.ghead{grid-column:1/-1;border:0;background:none;padding:6px 0 0;font-weight:600}
.gkinds{display:flex;flex-wrap:wrap;gap:6px;margin:4px 0}
.gkinds span{border:1px solid var(--line);border-radius:999px;padding:2px 10px;font-size:14px;background:var(--field)}
.gkinds span b{margin-left:4px}
.glist .pct{float:right;font-weight:600}
.glist i{display:block;height:5px;border-radius:3px;background:var(--ok);margin:4px 0}.glist li.low i{background:var(--warn)}
.glist small{display:block;color:var(--dim);font-size:13px;line-height:1.3}.glist small b{color:var(--warn)}
#toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:var(--card);color:var(--text);border:2px solid var(--line);border-radius:8px;padding:10px 14px;font-size:15px;opacity:0;transition:opacity .2s;pointer-events:none;max-width:92vw;z-index:3;box-shadow:0 4px 16px #0006}
#toast.show{opacity:1}#toast.bad{border-color:var(--bad)}#toast.good{border-color:var(--ok)}
@media(max-width:420px){#ver{display:none}}
@media(pointer:coarse){.small,.maprow button{min-height:48px}}
</style></head><body><main>
<div class=top><h1><span class=logo>Note<b>Flare</b></span> <small id=ver></small></h1>
<button id=panic class=small title="Stops every lit key (use if a note gets stuck)">All notes off</button><button id=bo class="small danger" aria-pressed=false title="Turns every light dark until you tap again">Blackout</button></div>
<header>
<canvas id=strip width=600 height=26 role=img aria-label="Live preview of the lights"></canvas>
<div class=chips id=chips><span class=chip>Connecting...</span></div>
<p id=offline role=alert hidden></p>
<form id=lockbar hidden><span>Settings are locked.</span><input id=pinin type=password inputmode=numeric aria-label="Settings PIN" placeholder="Type the PIN" autocomplete=off><button class=small>Unlock</button></form>
</header>

<section id=glsec><details open><summary><h2>Wearables</h2><span class=sum id=sum_gl></span></summary>
<p class=hint id=glsum aria-live=polite></p>
<div id=gkinds class=gkinds></div>
<label><span>Wearable brightness<span class=sub>glasses, cuffs and pendants; big chords are still held back to save the battery</span></span><span class=range><input id=glasses_bright type=range min=10 max=255 class=live><output></output></span></label>
<ul id=glist class=glist aria-label="Connected wearables"></ul>
<p class=hint>Everything that picks up the base over ESP-NOW, grouped by type. Ones that need charging come first in each group. A wearable that is switched off drops off the list after about 20 s. Only glasses take firmware updates from the base.</p>
</details></section>

<section><details open><summary><h2>Look</h2></summary>
<div class=row><button id=demo class=primary>&#9654; Play demo</button></div>
<p class=hint>Plays a scale, a held chord, a pitch bend and a drum groove on the strip and the glasses, so you can try a look without a keyboard.</p>
<h3>Saved looks</h3>
<div class=row id=looks></div>
<p class=hint>Tap a look to use it (no PIN needed). Program Change 9 to 16 on the control channel recalls looks 1 to 8.</p>
<div class=row><select id=look_slot aria-label="Look slot"></select><input id=look_name maxlength=16 placeholder="Name, e.g. Ballad" aria-label="Look name"><button id=look_save>Save current look</button><button id=look_clear>Clear slot</button></div>
<label><span>Strip brightness</span><span class=range><input id=brightness type=range min=0 max=255 class=live><output></output></span></label>
<p class=hint>Everything below shows on the strip and the glasses: effect, fade, width, speed, background, beat pulse, mod-wheel sparkle, pitch bend and drum pads, including knobs set up under Knobs and pads.</p>
<label><span>Effect</span><select id=effect class=live><option value=0>Keys</option><option value=1>Glow</option><option value=2>Ripple</option><option value=3>Comet</option><option value=4>Flash whole strip</option></select></label>
<label><span>Colours<span class=sub>for white keys, and black keys unless they have their own; strip and glasses</span></span><select id=palette class=live><option value=0>By pitch (C = red)</option><option value=1>Rainbow along the strip</option><option value=2>By how hard you play</option><option value=4>By MIDI channel</option><option value=3>One colour (accent)</option></select></label>
<label><span>Accent colour<span class=sub>used when Colours = One colour; also the kick drum and the beat pulse</span></span><input id=color type=color class=live></label>
<label><span>Black keys<span class=sub>their own colours, on the strip and the glasses</span></span><select id=palette_black class=live><option value=5>Same as white keys</option><option value=0>By pitch (C = red)</option><option value=1>Rainbow along the strip</option><option value=2>By how hard you play</option><option value=4>By MIDI channel</option><option value=3>One colour</option></select></label>
<label id=row_color_black><span>Black-key colour</span><input id=color_black type=color class=live></label>
<label><span>Background<span class=sub>shown between lit keys while you play; keep it very dark</span></span><input id=background type=color class=live></label>
<label><span>Fade after key release</span><span class=range><input id=fade_ms type=range min=0 max=5000 step=50 class=live><output></output></span></label>
<label><span>Width<span class=sub>size of the glow and the ripple ring</span></span><span class=range><input id=spread type=range min=0 max=50 class=live><output></output></span></label>
<label><span>Speed<span class=sub>how fast ripples and comets travel</span></span><span class=range><input id=speed type=range min=5 max=255 class=live><output></output></span></label>
</details></section>

<section><details><summary><h2>Keys</h2><span class=sum id=sum_keys></span></summary>
<p class=hint>Which notes your keyboard plays, so the lights line up with the keys.</p>
<div class=row><button id=learn class=primary>Learn from keyboard</button><button data-range="21,108">88 keys</button><button data-range="36,96">61 keys</button><button data-range="48,72">25 keys</button></div>
<label><span>Lowest note <b id=low_name></b><span class=sub>MIDI note number, 21 = A0</span></span><input id=note_low type=number min=0 max=127 inputmode=numeric class=live></label>
<label><span>Highest note <b id=high_name></b><span class=sub>108 = C8</span></span><input id=note_high type=number min=0 max=127 inputmode=numeric class=live></label>
<label><span>Layout</span><select id=layout class=live><option value=0>Even (all notes equal)</option><option value=1>Piano (black keys narrow)</option></select></label>
<label><span>Wrap notes outside the range<span class=sub>they move by octaves and still light something</span></span><input id=fold type=checkbox class=live></label>
</details></section>

<section><details><summary><h2>Send notes to</h2><span class=sum id=sum_mode></span></summary>
<p class=hint>Switching restarts the base: the lights go dark for about 10 s. Tap twice to switch.</p>
<div class=modes role=group aria-label="Send notes to">
<button data-mode=0>Glasses<small>no Wi-Fi needed</small></button>
<button data-mode=1>LED strip<small>WLED, over home Wi-Fi</small></button>
<button data-mode=2>Both<small>glasses + strip</small></button></div>
</details></section>

<section id=wledsec><details><summary><h2>LED strip (WLED)</h2><span class=sum id=sum_wled></span></summary>
<p class=hint id=wledoff>Only used when Send notes to is LED strip or Both.</p>
<label><span>WLED address<span class=sub>IP like 192.168.1.50, or a name like wled-lounge.local</span></span><input id=wled_host type=text class=live autocomplete=off autocapitalize=off></label>
<div class=row><button id=find>Find WLED</button><button id=segs>Load segments</button></div>
<div id=out class=list aria-live=polite></div>
<label><span>First LED<span class=sub>counted from 0</span></span><input id=led_start type=number min=0 max=9999 inputmode=numeric class=live></label>
<label><span>Number of LEDs<span class=sub>up to 1200</span></span><input id=led_count type=number min=1 max=1200 inputmode=numeric class=live></label>
<label><span>Reverse direction<span class=sub>lowest note at the far end</span></span><input id=reverse type=checkbox class=live></label>
<label><span>Matrix panel width<span class=sub>LEDs per row of a 2D panel, e.g. 32 for an 8&times;32; 0 = a strip</span></span><input id=matrix_w type=number min=0 max=1200 inputmode=numeric class=live></label>
<div id=mxopts hidden>
<p class=hint id=mxinfo></p>
<label><span>Matrix look</span><select id=matrix_style class=live><option value=0>Bars: each note rises, taller when played harder</option><option value=1>Piano roll: notes scroll up the panel</option><option value=2>Tall keys: each key lights its whole column</option></select></label>
<label><span>Panel wiring<span class=sub>choose WLED 2D if the panel is set up in WLED's 2D Configuration</span></span><select id=matrix_wiring class=live><option value=0>WLED 2D (or rows, left to right)</option><option value=1>Rows, zig-zag</option><option value=2>Columns, top to bottom</option><option value=3>Columns, zig-zag</option></select></label>
<label><span>Upside down<span class=sub>panel mounted the other way up</span></span><input id=matrix_flip type=checkbox class=live></label>
<label><span>Piano roll speed</span><span class=range><input id=matrix_scroll type=range min=2 max=60 class=live><output></output></span></label>
</div>
<label><span>Give the strip back to WLED after<span class=sub>seconds of silence, 0 = never</span></span><input id=idle_sec type=number min=0 max=3600 inputmode=numeric class=live></label>
<div class=row><button id=test>Show LED range (5 s)</button></div>
<p class=hint>Show LED range: green = first LED, red = last, blue every 10th. While you play, LEDs outside the range go dark, unless WLED's "Use main segment only" is on (WLED &rsaquo; Config &rsaquo; Sync Interfaces): then set First LED to 0.</p>
</details></section>

<section><details><summary><h2>MIDI</h2></summary>
<label><span>Listen on<span class=sub>the drum channels are always heard</span></span><select id=midi_ch class=live></select></label>
<label><span>Sustain pedal holds notes<span class=sub>glasses too</span></span><input id=sustain type=checkbox class=live></label>
<p id=drlbl>Drum channels<span class=sub>notes here are drum hits, not keys. 10 is the usual drum channel; an SP-404MKII uses one channel per bank</span></p><div class=dr id=drums role=group aria-labelledby=drlbl></div>
<label><span>Pitch bend slides keys<span class=sub>semitones at full bend, 0 = off</span></span><input id=bend_range type=number min=0 max=24 inputmode=numeric class=live></label>
<label><span>Aftertouch brightens keys</span><input id=pressure type=checkbox class=live></label>
<label><span>Mod wheel adds sparkle</span><input id=mod_sparkle type=checkbox class=live></label>
<label><span>Flash limiter (glasses)<span class=sub>keeps whole-view flashes from drums, the beat and the Flash effect to 3 a second (2 when the accent is red), for wearers with photosensitive epilepsy. Notes are never held back. Leave it on near an audience.</span></span><input id=flash_limit type=checkbox class=live></label>
<label><span>Flash limiter (strip)<span class=sub>the same for the LED strip or matrix: changes of the whole strip's brightness at most 3 a second</span></span><input id=strip_limit type=checkbox class=live></label>
<label><span>Gentle mode<span class=sub>for audiences and anyone who wants less motion: glow only, no beat pulse, sparkle or drum flashes, slow fades</span></span><input id=gentle type=checkbox class=live></label>
<label><span>Beat pulse from MIDI clock</span><span class=range><input id=beat_level type=range min=0 max=255 class=live><output></output></span></label>
<label><span>Control channel<span class=sub>Program 1-5 picks the effect, CC7 sets brightness; its notes are ignored</span></span><select id=ctl_ch class=live></select></label>
</details></section>

<section><details><summary><h2>Knobs and pads</h2></summary>
<p class=hint>Tap Learn, then move a knob or fader, or hit a pad or button on any controller: it now drives that function. Endless knobs are recognised by themselves. A learned pad no longer lights a key.</p>
<div class=row><button id=pre_apc>APC40 mkII preset</button><button id=pre_mpk>Knobs on CC 70-77</button><button id=pre_clear class=danger>Clear all</button></div>
<div id=maps></div>
<p class=hint>APC40 mkII preset (generic mode): master fader = brightness, the 8 device knobs = fade, width, speed, colour, background, beat, effect, colours; scene launch 1-5 = effects; Stop All Clips = all notes off; PAN = next colours; SENDS = demo; USER = blackout. Channel doesn't matter (the device knobs change channel with the selected track).</p>
</details></section>

<section><details><summary><h2>Wi-Fi</h2></summary>
<p class=hint>Nothing here saves until you tap Save. The base only joins your home Wi-Fi when it sends notes to an LED strip (or Both).</p>
<label><span>Home Wi-Fi name</span><input id=wifi_ssid type=text autocomplete=off autocapitalize=off></label>
<div class=row><button id=scan>Scan for networks</button></div><div id=nets class=list aria-live=polite></div>
<label><span>Wi-Fi password</span><input id=wifi_pass type=password autocomplete=new-password><button type=button id=showpw class=small aria-pressed=false aria-label="Show password">Show</button></label>
<label><span>Then send notes to</span><select id=after><option value=1>LED strip</option><option value=2>Both</option><option value=0>Glasses (stay off Wi-Fi)</option></select></label>
<label><span>Name on the network<span class=sub>this page's address: http://NAME.local (letters, digits and -)</span></span><input id=hostname type=text autocomplete=off autocapitalize=off></label>
<label><span>Setup hotspot password<span class=sub>8 or more characters</span></span><input id=ap_pass type=password autocomplete=new-password placeholder="unchanged"></label>
<label><span>Keep the hotspot on in Glasses mode<span class=sub>so you can open this page without home Wi-Fi</span></span><input id=ap_always type=checkbox></label>
<div class=row><button id=savewifi class=primary>Save and restart</button></div>
<p class=hint id=wifihint>If the home Wi-Fi isn't there (on stage, say) the base opens its own hotspot on channel 1 instead, so the glasses keep working and this page is at http://192.168.4.1.</p>
</details></section>

<section id=fwsec><details><summary><h2>Firmware updates</h2><span class=sum id=sum_fw></span></summary>
<h3>Base</h3>
<p class=hint id=fwbase></p>
<label><span>Base firmware file<span class=sub>base_station.ino.bin from the build folder</span></span><input id=fbase type=file accept=".bin"></label>
<div class=row><button id=upbase class=primary>Update the base</button></div>
<h3>Glasses</h3>
<p class=hint>The base keeps one glasses firmware and passes it on over the air. Pairs update while switched on, near the base and not playing (5 s idle), with some battery left. Their keys fill up blue as it downloads, flash green when done, then they restart by themselves.</p>
<label><span>Glasses firmware file<span class=sub>glasses.ino.bin from the build folder</span></span><input id=fgl type=file accept=".bin"></label>
<div class=row><button id=upgl>Load glasses firmware</button></div>
<p class=hint id=fwgl aria-live=polite></p>
<div class=row><button id=offer class=primary disabled>Send to glasses</button></div>
<progress id=fwprog max=1 value=0 hidden></progress>
</details></section>

<section><details><summary><h2>Security and system</h2></summary>
<label><span>Settings PIN<span class=sub>4 to 8 digits; needed to change anything and to update firmware. Set the first one from a phone on the base's hotspot (or over USB).</span></span><input id=new_pin type=password inputmode=numeric autocomplete=new-password placeholder="unchanged"></label>
<div class=row><button id=savepin>Save PIN</button><button id=clearpin>Remove PIN</button></div>
<label><span>Status light on the base</span><select id=status_led class=live><option value=0>Everything</option><option value=1>Note flashes only</option><option value=2>Off</option></select></label>
<ul class=hint><li>Green / blue flash: note from 5-pin MIDI / USB</li><li>Magenta tick every 3 s: glasses connected (one tick per pair)</li><li>Red double blink: glasses battery low</li><li>White tick: MIDI clock beat</li><li>Dim orange: sending to WLED; orange double blink: WLED not answering</li><li>Cyan: joining Wi-Fi (steady) or hotspot on (blinking)</li><li>Yellow fast blink: waiting for Learn</li><li>Red breathing: Blackout</li><li>Rainbow: demo</li><li>Two white blinks: settings saved</li><li>Solid red: radio failed</li></ul>
<div class=row><button id=reboot>Restart base</button></div>
<div class=row><button id=factory class=danger>Erase all settings and Wi-Fi</button></div>
<p class=hint>Erasing can't be undone: the base starts as new, with the hotspot password noteflare.</p>
<p class=hint id=sysinfo></p>
</details></section>
<div id=toast role=status aria-live=polite></div>
</main>
<script>
const $=s=>document.querySelector(s),$$=s=>document.querySelectorAll(s);
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const NAMES=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'],nn=n=>n<0?'-':NAMES[n%12]+(Math.floor(n/12)-1);
const MODES=['Glasses','LED strip','Glasses + strip'],LBL={drum_chs:'Drum channels',map:'Knobs and pads',pin:'PIN',new_pin:'PIN',mode:'Send notes to'};
let cfg=null,st={},learning=0,down=0,pin='',lastRev=null,lastLearn=-1,lastGl='',lost=0;
try{pin=sessionStorage.pin||''}catch(e){}
for(let c=0;c<=16;c++){$('#midi_ch').add(new Option(c?'Channel '+c:'All channels',c));$('#ctl_ch').add(new Option(c?'Channel '+c:'Off',c))}
function toast(t,ms,k){const e=$('#toast');e.textContent=t;e.className='show'+(k?' '+k:'');clearTimeout(e.t);e.t=setTimeout(()=>e.className='',ms||2500)}
function labelOf(k){if(LBL[k])return LBL[k];const e=document.getElementById(k),l=e&&e.closest('label');return l?l.querySelector('span').firstChild.textContent.trim():k}
const nice=s=>s.replace(/^(\w+):/,(m,k)=>labelOf(k)+':');
async function api(u,d){const o={signal:AbortSignal.timeout?AbortSignal.timeout(5000):undefined};
if(d){o.method='POST';o.body=new URLSearchParams(d);o.headers={'X-NoteFlare':'1'};if(pin)o.headers['X-NoteFlare-Pin']=pin}
const r=await fetch(u,o);if(r.status==403){pin='';try{sessionStorage.removeItem('pin')}catch(e){}showLock(1);toast('Not saved: settings are locked. Type the PIN at the top of the page.',6000,'bad');throw new Error('locked')}
if(!r.ok&&r.status!=400)throw new Error('http');return r.json()}
const fail=e=>{if(e.message!='locked')toast("Couldn't reach the base, so that didn't happen. Check this device is on the base's Wi-Fi.",6000,'bad')};
// two taps instead of confirm(), which captive-portal browsers block
function arm(b,f,t){const undo=()=>{clearTimeout(b.tm);delete b.dataset.a;b.innerHTML=b.dataset.t;b.classList.remove('armed')};
if(b.dataset.a){undo();f();return}
b.dataset.a=1;b.dataset.t=b.innerHTML;b.textContent=t||'Tap again to confirm';b.classList.add('armed');toast((t||'Tap again to confirm')+' (or wait to cancel)',4000);b.tm=setTimeout(undo,4000)}
const act=(u,m,d)=>api(u,d||{}).then(()=>m&&toast(m,3000,'good'),fail);
function showLock(on){$('#lockbar').hidden=!(on&&!pin)}
const FMT={brightness:v=>Math.round(v/2.55)+'%',glasses_bright:v=>Math.round(v/2.55)+'%',beat_level:v=>v==0?'off':Math.round(v/2.55)+'%',fade_ms:v=>(v/1000).toFixed(v%1000?2:1).replace(/0$/,'')+' s',spread:v=>v+' LEDs',speed:v=>v+' LEDs/s',matrix_scroll:v=>v+' rows/s'};
function outs(){$$('.range input').forEach(i=>{const v=+i.value,t=FMT[i.id]?FMT[i.id](v):v;i.nextElementSibling.textContent=t;i.setAttribute('aria-valuetext',t)})}
function fill(){for(const[k,v]of Object.entries(cfg)){const e=document.getElementById(k);if(!e||/pass|pin/.test(k)||e===document.activeElement)continue;
if(e.type=='checkbox')e.checked=v;else e.value=v}
$('#wifi_pass').placeholder=cfg.wifi_pass_set?'saved (leave empty to keep)':'';
$('#low_name').textContent=nn(+cfg.note_low);$('#high_name').textContent=nn(+cfg.note_high);
$('#sum_keys').textContent=nn(+cfg.note_low)+' to '+nn(+cfg.note_high);$('#sum_mode').textContent=MODES[cfg.mode];
$('#sum_wled').textContent=cfg.mode==0?'not in use':cfg.wled_host||'not set';$('#wledoff').hidden=cfg.mode!=0;
$('#row_color_black').hidden=cfg.palette_black!=3;
{const mw=+cfg.matrix_w,mh=mw?Math.floor(cfg.led_count/mw):0,on=mw>=2&&mh>=2;$('#mxopts').hidden=!on;
$('#mxinfo').textContent=on?'Matrix '+mw+' wide × '+mh+' rows. The keys run across the '+mw+' columns: a narrower note range (Keys section) gives each key more room. Show LED range on a matrix: top row blue, top-left green, bottom-right red.'+(mw*mh<cfg.led_count?' The last '+(cfg.led_count-mw*mh)+' LEDs stay dark.':''):'';sizeCanvas()}
$$('[data-mode]').forEach(b=>{const on=b.dataset.mode==cfg.mode;b.classList.toggle('on',on);b.setAttribute('aria-pressed',on)});
$('#after').value=cfg.mode==0?1:cfg.mode;
outs();drums();maps()}
function drums(){const d=$('#drums');if(!d.children.length)for(let c=1;c<=16;c++){const l=document.createElement('label');l.innerHTML=c+'<input type=checkbox aria-label="Drum channel '+c+'" data-c='+(c-1)+'>';d.append(l)}
d.querySelectorAll('input').forEach(i=>{i.checked=cfg.drum_chs>>i.dataset.c&1;i.onchange=()=>{let m=0;d.querySelectorAll('input').forEach(x=>{if(x.checked)m|=1<<x.dataset.c});save({drum_chs:m})}})}
const FN=[['bright','Brightness'],['fade','Fade'],['width','Width'],['speed','Speed'],['hue','Accent colour'],['bg','Background'],['beat','Beat pulse'],['effect','Effect'],['palette','Colours'],['blackout','Blackout (button)'],['alloff','All notes off (button)'],['demo','Play demo (button)'],['nextfx','Next effect (button)'],['nextpal','Next colours (button)'],['fx1','Effect: Keys'],['fx2','Effect: Glow'],['fx3','Effect: Ripple'],['fx4','Effect: Comet'],['fx5','Effect: Flash']];
function parseMap(s){const m={};(s||'').split(';').forEach(x=>{const[k,v]=x.split(':');if(v)m[k]=v.split('.').map(Number)});return m}
function mapStr(m){return Object.entries(m).map(([k,v])=>k+':'+v.join('.')).join(';')+(Object.keys(m).length?';':'')}
function bindText(b){if(!b)return'not set';const ch=b[1]==16?'any channel':'ch '+(b[1]+1);return(b[0]==1?'CC '+b[2]:'note '+nn(b[2])+' ('+b[2]+')')+', '+ch+(b[3]?', endless':'')}
function maps(){const m=parseMap(cfg.map),box=$('#maps');box.innerHTML='';FN.forEach(([k,label],i)=>{const r=document.createElement('div');r.className='maprow';
r.innerHTML='<span>'+label+'<small>'+(st.map_learn==i?'<b>Move a control now...</b>':bindText(m[k]))+'</small></span>';
const l=document.createElement('button');l.textContent=st.map_learn==i?'Cancel':'Learn';l.setAttribute('aria-label',l.textContent+': '+label);l.onclick=()=>act('/api/maplearn',st.map_learn==i?'':'Move a knob or hit a pad for: '+label,{f:st.map_learn==i?-1:i}).then(status);
const x=document.createElement('button');x.textContent='✕';x.setAttribute('aria-label','Clear '+label);x.disabled=!m[k];x.onclick=()=>{delete m[k];save({map:mapStr(m)},1).then(()=>toast(label+' cleared'))};r.append(l,x);box.append(r)})}
function preset(m,name){save({map:mapStr(m)},1).then(r=>r&&!r.errors.length&&toast(name+' loaded',3000,'good'))}
$('#pre_apc').onclick=()=>{const m={bright:[1,16,14,0],fade:[1,16,16,0],width:[1,16,17,0],speed:[1,16,18,0],hue:[1,16,19,0],bg:[1,16,20,0],beat:[1,16,21,0],effect:[1,16,22,0],palette:[1,16,23,0],fx1:[2,16,82,0],fx2:[2,16,83,0],fx3:[2,16,84,0],fx4:[2,16,85,0],fx5:[2,16,86,0],alloff:[2,16,81,0],nextpal:[2,16,87,0],demo:[2,16,88,0],blackout:[2,16,89,0]};preset(m,'APC40 mkII preset')};
$('#pre_mpk').onclick=()=>{const m=parseMap(cfg.map);['bright','fade','width','speed','hue','bg','beat','effect'].forEach((k,i)=>m[k]=[1,16,70+i,0]);preset(m,'Knobs on CC 70-77')};
$('#pre_clear').onclick=e=>arm(e.target,()=>save({map:''},1).then(r=>r&&toast('All knob and pad mappings cleared')),'Tap again to clear all');
async function load(){cfg=await api('/api/config');fill()}
function restarting(msg){down=1;toast(msg,9000);$('#chips').innerHTML='<span class="chip warn">Restarting...</span>'}
function flash(ks){ks.forEach(k=>{const e=document.getElementById(k);if(e){e.classList.add('saved');setTimeout(()=>e.classList.remove('saved'),1500)}})}
async function save(d,quiet){const ks=Object.keys(d);try{const r=await api('/api/config',d);
if(r.errors.length){toast('Not saved. '+r.errors.map(nice).join(' · '),7000,'bad');load();return r}
if(!r.restart){if(!quiet){toast('Saved'+(ks.length<3?': '+ks.map(labelOf).join(', '):''),2000,'good');flash(ks)}load()}return r}catch(e){fail(e)}}
$$('.live').forEach(e=>{e.addEventListener('change',()=>save({[e.id]:e.type=='checkbox'?(e.checked?1:0):e.value}));
if(e.type=='range')e.addEventListener('input',outs)});
function leaveMsg(m){return m!=0&&cfg.mode==0?'Restarting onto your home Wi-Fi. Put this phone back on '+(cfg.wifi_ssid||'your Wi-Fi')+', then open http://'+(cfg.hostname||'noteflare')+'.local':
m==0&&cfg.mode!=0?'Restarting. Join the NoteFlare hotspot, then open http://192.168.4.1':'Restarting, back in about 15 s'}
$$('[data-mode]').forEach(b=>b.onclick=()=>{const m=b.dataset.mode;if(!cfg||m==cfg.mode)return;
if(m!=0&&!cfg.wifi_ssid){toast('Set up your home Wi-Fi first: pick it in the Wi-Fi section and choose "Then send notes to".',7000,'bad');const w=$('#wifi_ssid').closest('details');w.open=true;w.scrollIntoView();return}
arm(b,async()=>{const msg=leaveMsg(m);const r=await save({mode:m});if(r&&r.restart)restarting(msg)},'Tap again to switch')});
$$('[data-range]').forEach(b=>b.onclick=()=>save({note_low:b.dataset.range.split(',')[0],note_high:b.dataset.range.split(',')[1]}));
$('#learn').onclick=()=>act('/api/learn','Press your lowest key, then your highest');
$('#test').onclick=()=>act('/api/test','LED range lit for 5 s');
$('#demo').onclick=()=>act('/api/demo','Playing the demo');
$('#panic').onclick=()=>act('/api/panic','All notes off');
$('#bo').onclick=()=>act('/api/blackout',st.blackout?'Lights back on':'Blackout: all lights dark',{on:st.blackout?0:1}).then(status);
$('#reboot').onclick=e=>arm(e.target,()=>act('/api/reboot').then(()=>restarting('Restarting, back in about 15 s')),'Tap again to restart');
$('#factory').onclick=e=>arm(e.target,()=>act('/api/factory').then(()=>restarting('Erased. Join the NoteFlare hotspot (password noteflare) to set up again.')),'Tap again to erase everything');
function looks(l){const b=$('#looks');b.innerHTML='';const d=document.createElement('button');d.textContent='Default look';
d.onclick=()=>arm(d,()=>api('/api/look',{action:'recall',slot:0}).then(r=>{if(r.error)return toast(r.error,4000,'bad');toast('Default look',2000,'good')},fail),'Tap again for the default look');b.append(d);
const sel=$('#look_slot'),cur=sel.value;sel.innerHTML='';l.forEach(x=>{const o=document.createElement('option');o.value=x.slot;o.textContent=x.slot+(x.used?': '+x.name:': (empty)');sel.append(o);
if(!x.used)return;const t=document.createElement('button');t.textContent=x.slot+' '+x.name;t.onclick=()=>api('/api/look',{action:'recall',slot:x.slot}).then(r=>{if(r.error)return toast(r.error,4000,'bad');toast(x.name,2000,'good')},fail);b.append(t)});if(cur)sel.value=cur}
function loadLooks(){api('/api/looks').then(r=>looks(r.looks)).catch(()=>{})}
$('#look_save').onclick=()=>{const n=$('#look_name').value.trim();if(!n){toast('Give the look a name',4000,'bad');return}
api('/api/look',{action:'save',slot:$('#look_slot').value,name:n}).then(r=>{if(r.error)return toast(r.error,5000,'bad');looks(r.looks);$('#look_name').value='';toast('Saved as '+n,3000,'good')},fail)};
$('#look_clear').onclick=e=>arm(e.target,()=>api('/api/look',{action:'clear',slot:$('#look_slot').value}).then(r=>{if(r.error)return toast(r.error,4000,'bad');looks(r.looks)},fail),'Tap again to clear');
loadLooks();
$('#lockbar').onsubmit=async e=>{e.preventDefault();pin=$('#pinin').value;try{await api('/api/config',{});try{sessionStorage.pin=pin}catch(x){}$('#pinin').value='';showLock(0);toast('Unlocked in this browser tab',3000,'good')}catch(x){if(x.message=='locked')toast('That PIN is wrong. Try again.',5000,'bad');else fail(x)}};
$('#showpw').onclick=e=>{const p=$('#wifi_pass'),s=p.type=='password';p.type=s?'text':'password';e.target.textContent=s?'Hide':'Show';e.target.setAttribute('aria-pressed',s)};
$('#savepin').onclick=async()=>{const v=$('#new_pin').value;if(!/^\d{4,8}$/.test(v)){toast('The PIN must be 4 to 8 digits',4000,'bad');return}
const r=await save({new_pin:v},1);if(r&&!r.errors.length){pin=v;try{sessionStorage.pin=v}catch(e){}$('#new_pin').value='';toast('PIN saved. Keep it somewhere safe.',5000,'good')}};
$('#clearpin').onclick=e=>arm(e.target,async()=>{const r=await save({new_pin:''},1);if(r&&!r.errors.length)toast('PIN removed',3000,'good')},'Tap again to remove');
$('#savewifi').onclick=async()=>{const d={hostname:$('#hostname').value.trim(),ap_always:$('#ap_always').checked?1:0,mode:$('#after').value};
const ss=$('#wifi_ssid').value.trim();if(ss)d.wifi_ssid=ss;else if(d.mode!=0){toast('Type or pick your home Wi-Fi name',4000,'bad');return}
if($('#wifi_pass').value)d.wifi_pass=$('#wifi_pass').value;if($('#ap_pass').value)d.ap_pass=$('#ap_pass').value;
const msg=d.mode!=0?'Saved. The base restarts onto '+ss+'. Put this phone back on '+ss+', then open http://'+(d.hostname||'noteflare')+'.local . If it can\'t join, its hotspot comes back after about 20 s.':'Saved, restarting';
const r=await save(d);if(r&&r.restart){restarting(msg);$('#wifihint').textContent=msg}};
$('#scan').onclick=async()=>{const b=$('#scan');b.textContent='Scanning...';try{let r=await api('/api/scan?new=1');
for(let i=0;r.busy&&i<30;i++){await new Promise(z=>setTimeout(z,700));r=await api('/api/scan')}
const l=r.networks||[];$('#nets').innerHTML='';l.forEach(n=>{const x=document.createElement('button');
x.textContent=n.ssid+(n.rssi>-60?' (strong signal)':n.rssi>-75?' (ok signal)':' (weak signal)');x.onclick=()=>{$('#wifi_ssid').value=n.ssid;$('#nets').innerHTML='';$('#wifi_pass').focus()};$('#nets').append(x)});
b.textContent=l.length?'Scan again':'Nothing found, scan again'}catch(e){b.textContent='Scan for networks';fail(e)}};
function use(start,count,label){$('#out').innerHTML='';save({led_start:start,led_count:Math.min(count,1200)});
if(count>1200)toast(label+' has '+count+' LEDs; the base drives the first 1200',5000)}
function choice(t,f){const b=document.createElement('button');b.textContent=t;b.onclick=f;$('#out').append(b)}
$('#find').onclick=async()=>{$('#out').textContent='Searching...';try{const l=await api('/api/discover',{});if(l.error){$('#out').textContent=l.error;return}$('#out').innerHTML='';
if(!l.length)$('#out').textContent='No WLED found. Type its IP address instead: in the WLED app it is under the device name (looks like 192.168.1.50).';
l.forEach(w=>choice(w.name+'   '+w.ip,()=>{$('#out').innerHTML='';save({wled_host:w.ip})}))}catch(e){$('#out').textContent="Search failed: couldn't reach the base"}};
$('#segs').onclick=async()=>{$('#out').textContent='Asking WLED...';try{
const j=await api('/api/wled',{q:'si',host:$('#wled_host').value});
if(j.error){$('#out').textContent=j.error;return}$('#out').innerHTML='';
const total=j.info.leds.count,mx=j.info.leds.matrix;
if(mx&&mx.w>1&&mx.h>1)choice('Matrix panel: '+j.info.name+', '+mx.w+' × '+mx.h,()=>{$('#out').innerHTML='';save({led_start:0,led_count:Math.min(mx.w*mx.h,1200),matrix_w:mx.w,matrix_wiring:0})});
choice('Whole strip: '+j.info.name+', '+total+' LEDs',()=>use(0,total,'The strip'));
j.state.seg.forEach(s=>{const n=s.stop-s.start,t='Segment '+s.id+(s.n?' "'+s.n+'"':'')+': LEDs '+s.start+'-'+(s.stop-1)+' ('+n+')';choice(t,()=>use(s.start,n,t))})}
catch(e){$('#out').textContent='No answer from the WLED'}};
// Live preview: one request at a time, slower when there's nothing to stream
const cv=$('#strip'),cx=cv.getContext('2d');
// A matrix panel previews as a grid (the base sends it row by row from the top), a strip as one bar
function mxSize(){if(!cfg)return null;const w=+cfg.matrix_w,h=w?Math.floor(cfg.led_count/w):0;return w>=2&&h>=2?[w,h]:null}
function sizeCanvas(){const m=mxSize(),cw=cv.clientWidth,h=m?Math.min(220,Math.round(cw/m[0]*m[1])):26;
cv.style.height=h+'px';cv.width=cw*devicePixelRatio;cv.height=h*devicePixelRatio}
addEventListener('resize',sizeCanvas);sizeCanvas();
async function frame(){try{const t=await(await fetch('/api/frame',{signal:AbortSignal.timeout?AbortSignal.timeout(3000):undefined})).text(),n=t.length/6;
const m=mxSize()&&n==mxSize()[0]*mxSize()[1]?mxSize():[Math.max(n,1),1],w=cv.width/m[0],h=cv.height/m[1],gap=w>3&&h>3?1:0;
cx.fillStyle='#000';cx.fillRect(0,0,cv.width,cv.height);
for(let i=0;i<n;i++){const c=[0,2,4].map(k=>Math.round(255*Math.pow(parseInt(t.substr(i*6+k,2),16)/255,1/2.2)));
if(c[0]+c[1]+c[2]<6)continue;cx.fillStyle='rgb('+c+')';cx.fillRect(i%m[0]*w,Math.floor(i/m[0])*h,Math.max(w-gap,1),m[1]>1?Math.max(h-gap,1):cv.height)}}catch(e){}}
async function frameLoop(){if(!document.hidden&&!down)await frame();setTimeout(frameLoop,st.notes||st.streaming?120:400)}
function offline(t){const e=$('#offline');e.hidden=!t;if(t&&e.textContent!=t)e.textContent=t}
// Wearables (every ESP-NOW client): counts by type, a chip in the header, the list grouped by type
const KIND={glasses:['Glasses','pair','pairs'],cuff:['Arpeggio cuff','cuff','cuffs'],urchin:['Urchin pendant','Urchin','Urchins'],pendant:['Fifths pendant','pendant','pendants'],other:['Other','device','devices']},KORD=Object.keys(KIND);
function kindOf(g){return KIND[g.kind]?g.kind:g.kind?'other':'glasses'}
function nOf(k,n){return n+' '+(n==1?KIND[k][1]:KIND[k][2])}
function glasses(){const G=(st.glasses||[]).slice().sort((a,b)=>(KORD.indexOf(kindOf(a))-KORD.indexOf(kindOf(b)))||(b.low-a.low)||(a.pct-b.pct)||(a.id<b.id?-1:1)),low=G.filter(g=>g.low).length,usb=G.filter(g=>g.usb).length;
const cnt={};G.forEach(g=>{const k=kindOf(g);cnt[k]=(cnt[k]||0)+1});const ks=KORD.filter(k=>cnt[k]),parts=ks.map(k=>nOf(k,cnt[k]));
$('#sum_gl').textContent=G.length?G.length+' on'+(low?', '+low+' low':''):'none heard';
const s=st.mode==1?'Wearables are not used while Send notes to is LED strip.':G.length?G.length+' connected: '+parts.join(', ')+(low?'. '+low+(low==1?' needs':' need')+' charging':'')+(usb?'. '+usb+' on USB power':'')+'.':'Nothing heard yet. Switch on a pair of glasses, a cuff or a pendant: it shows up here within a few seconds.';
if($('#glsum').textContent!=s)$('#glsum').textContent=s;
const kh=ks.map(k=>'<span>'+KIND[k][0]+'<b>'+cnt[k]+'</b></span>').join('');if($('#gkinds').innerHTML!=kh)$('#gkinds').innerHTML=kh;
let last='';const h=G.map(g=>{const k=kindOf(g),sig=Math.min(g.rssi,g.base_rssi),sw=sig>-67?'good':sig>-80?'fair':'weak',gl=k=='glasses';
const head=k!=last?'<li class=ghead>'+KIND[k][0]+' &middot; '+cnt[k]+'</li>':'';last=k;
return head+'<li'+(g.low?' class=low':'')+' title="'+KIND[k][0]+' '+esc(g.id)+': '+(g.mv/1000).toFixed(2)+' V, signal '+g.rssi+'/'+g.base_rssi+' dBm, firmware '+esc(g.fw)+'"><b>'+esc(g.id)+'</b>'+(g.mv?'<span class=pct>'+g.pct+'%</span>':'')+'<i style="width:'+(g.mv?Math.max(g.pct,3):0)+'%"></i><small>'+(g.low?'<b>Charge me</b><br>':'')+(g.mv?'':'no battery reading<br>')+(g.usb?'on USB<br>':'')+'signal '+sw+(g.loss>=5?', '+g.loss+'% missed':'')+(g.age>8?'<br>heard '+g.age+' s ago':'')+(gl&&st.ota&&st.ota.offer_s?'<br>'+(g.ota&&st.ota.glasses_md5.startsWith(g.ota)?'<b>updated</b>':'firmware '+esc(g.fw)+', waiting'):'<br>v'+esc(g.fw))+'</small></li>'}).join('');
if(h!=lastGl){$('#glist').innerHTML=h;lastGl=h}
return st.mode==1?'':G.length?'<a href=#glsec class="chip'+(low?' warn':' ok')+'">'+(ks.length==1?KIND[ks[0]][0]:'Wearables')+' <b>'+G.length+'</b>'+(low?' &middot; <b>'+low+(low==1?' needs':' need')+' charging</b>':'')+'</a>':'<a href=#glsec class=chip>no wearables heard</a>'}
// Firmware: uploads go with XMLHttpRequest for a progress bar
function upload(u,f,done){if(!f){toast('Choose a .bin file first',4000,'bad');return}
const x=new XMLHttpRequest(),pr=$('#fwprog'),fd=new FormData();fd.append('file',f,f.name);pr.hidden=false;pr.value=0;
x.upload.onprogress=e=>{if(e.lengthComputable)pr.value=e.loaded/e.total};
x.onload=()=>{pr.hidden=true;let r={};try{r=JSON.parse(x.responseText)}catch(e){}
if(x.status==403){showLock(1);toast('Settings are locked. Type the PIN at the top of the page.',6000,'bad');return}
if(x.status!=200||r.error){toast(r.error||'Upload failed ('+x.status+')',8000,'bad');return}done(r)};
x.onerror=()=>{pr.hidden=true;fail(new Error('net'))};
x.open('POST',u);x.setRequestHeader('X-NoteFlare','1');if(pin)x.setRequestHeader('X-NoteFlare-Pin',pin);x.send(fd)}
$('#upbase').onclick=e=>arm(e.target,()=>upload('/api/ota/base',$('#fbase').files[0],()=>restarting('Updated. The base restarts into the new firmware; back in about 15 s.')),'Tap again: the base restarts');
$('#upgl').onclick=()=>upload('/api/ota/glasses',$('#fgl').files[0],r=>{st.ota=r;fwinfo();toast('Glasses firmware loaded'+(r.glasses_fw?' (v'+r.glasses_fw+')':''),3000,'good')});
$('#offer').onclick=()=>{const on=!(st.ota&&st.ota.offer_s);api('/api/ota/offer',{on:on?1:0}).then(r=>{if(r.error)return toast(r.error,6000,'bad');st.ota=r;fwinfo();toast(!on?'Stopped sending':st.net=='hotspot'?'Sending to glasses for 5 minutes. This phone drops off the hotspot meanwhile: join it again afterwards.':'Sending to glasses for 20 minutes',on&&st.net=='hotspot'?9000:3000,'good')},fail)};
function fwinfo(){const o=st.ota;if(!o)return;const G=(st.glasses||[]).filter(g=>kindOf(g)=='glasses'),tag=o.glasses_md5.slice(0,4),done=G.filter(g=>g.ota&&g.ota==tag).length;
$('#fwbase').textContent='Running v'+st.version+' (slot '+o.slot+'). Uploading a new one takes about 30 s, then the base restarts. Updating the base clears any glasses firmware loaded here.';
$('#fwgl').textContent=o.glasses_size?'Loaded: '+(o.glasses_fw?'v'+o.glasses_fw+', ':'')+(o.glasses_size/1048576).toFixed(2)+' MB.'+(o.offer_s?' Sending: '+done+' of '+G.length+' pairs updated, '+Math.ceil(o.offer_s/60)+' min left.':''):'No glasses firmware loaded.';
const b=$('#offer');b.disabled=!o.glasses_size;b.textContent=o.offer_s?'Stop sending':'Send to glasses';b.classList.toggle('primary',!o.offer_s);
$('#sum_fw').textContent=o.offer_s?'sending to glasses':'v'+st.version}
async function status(){try{st=await api('/api/status');const c=[];offline('');
if(lost&&!down)toast('Connected to the base again',3000,'good');
if(down||lost||!cfg){down=0;lost=0;load().catch(()=>{})}
const net={online:'Wi-Fi <b>'+esc(st.ssid)+'</b>',connecting:'joining <b>'+esc(st.ssid)+'</b>...',hotspot:'hotspot <b>'+esc(st.hotspot)+'</b>',radio:'Wi-Fi off'}[st.net];
c.push('<span class=chip>Sending to <b>'+MODES[st.mode]+'</b></span>');
if(st.blackout)c.push('<span class="chip warn"><b>BLACKOUT on</b></span>');
if(st.foreign_base)c.push('<span class="chip warn">Another NoteFlare base is on this channel: both drive the same glasses</span>');
c.push(glasses());
if(st.mode)c.push(st.wled_ip?(st.wled_down?'<span class="chip warn">Strip: WLED not answering</span>':'<span class="chip ok">Strip <b>'+(st.streaming?'live':'ready')+'</b></span>'):'<span class="chip warn">Strip: WLED '+(cfg&&cfg.wled_host?'not found':'not set')+'</span>');
c.push('<span class=chip>'+net+'</span>');
c.push('<span class=chip>playing <b>'+st.notes+'</b> &middot; last <b>'+nn(st.last_note)+'</b>'+(st.pedal?' &middot; <b>pedal</b>':'')+'</span>');
if(st.clock)c.push('<span class=chip>clock <b>'+st.bpm+' BPM</b></span>');
if(st.locked)c.push('<span class=chip>'+(pin?'unlocked':'locked')+'</span>');
if(st.learn)c.push('<span class="chip warn">'+(st.learn==1?'Press the LOWEST key':'Now the HIGHEST key')+'</span>');
if(st.map_learn>=0)c.push('<span class="chip warn">Learn: move a control for <b>'+FN[st.map_learn][1]+'</b></span>');
if(cfg&&(st.cfg_rev!=lastRev||st.map_learn!=lastLearn)){if(lastRev!=null)load().catch(()=>{});lastRev=st.cfg_rev;lastLearn=st.map_learn}
fwinfo();$('#chips').innerHTML=c.join('');$('#ver').textContent='v'+st.version;showLock(st.locked);
const bo=$('#bo');bo.classList.toggle('on',st.blackout);bo.setAttribute('aria-pressed',!!st.blackout);bo.textContent=st.blackout?'Lights on':'Blackout';
$('#sysinfo').textContent='Firmware '+st.version+', up '+Math.floor(st.uptime/60)+' min. Radio channel '+st.channel+(st.net=='online'?', address '+st.ip:'')+(st.mode&&st.streaming?', strip '+st.fps+' fps':'')+'.';
if(learning&&!st.learn){load();toast('Key range learned',3000,'good')}learning=st.learn}
catch(e){if(e.message=='locked')return;lost=1;$('#glsum').textContent='Base not answering: this list may be out of date.';$('#chips').innerHTML='<span class="chip warn">'+(down?'Restarting...':'Base not answering')+'</span>';
offline(down?'Restarting... this page reconnects by itself.':"Can't reach the base. Changes won't save until it's back. Check this device is on the same Wi-Fi as the base, or on its NoteFlare hotspot.")}}
async function statusLoop(){if(!document.hidden)await status();setTimeout(statusLoop,down?3000:1500)}
$('#chips').onclick=e=>{if(e.target.closest('a'))$('#glsec details').open=true};
if(location.hash=='#all')$$('details').forEach(d=>d.open=true);
load().catch(()=>{});statusLoop();frameLoop();
</script></body></html>)HTML";
