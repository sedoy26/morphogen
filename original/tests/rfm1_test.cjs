const fs=require('fs'),assert=require('assert');
const b=fs.readFileSync('MORPHOGEN-0.5.1.rfm1'),m=new WebAssembly.Module(b),e=new WebAssembly.Instance(m).exports;
const meta=JSON.parse(Buffer.from(WebAssembly.Module.customSections(m,'rfm1')[0]));for(const k of ['rfm1','abi','id','name','version','license','source_url'])assert(meta[k]);assert.equal(meta.abi,6);assert.equal(e.memory.buffer.byteLength,4194304);assert(!WebAssembly.Module.imports(m).length);
const layout=[115384,0,4,8,12,16,44,48,75,102,146,148,115348,115352,115366,115373,115380,192,0,4,8,12,16,20,24,28,32,36,92,96,100,104,108,188];for(let i=0;i<layout.length;i++)assert.equal(e.rfm1_layout(i),layout[i]);
let d=new DataView(e.memory.buffer),p=d.getUint32(e.rfm1_get(6)+100,true),ms=0,buf=e.rfm1_alloc(512),s=e.rfm1_alloc(76),acc=0;
function run(n){for(let j=0;j<n;j++,ms++){e.rfm1_tick(ms);if(ms%15===0)e.rfm1_frame();else e.rfm1_idle();if(ms%3===0){e.rfm1_audio(buf,128);for(let x of new Int16Array(e.memory.buffer,buf,256))acc+=Math.abs(x);}}}
function tap(i){const id=d.getUint8(p+115352+i);d.setUint32(p+12,1<<id,true);run(1);}
function ctl(k){assert(e.rfm1_sim1_ctl(k,s));return [d.getInt32(s,true),d.getInt32(s+4,true),d.getInt32(s+8,true)];}
e.rfm1_flash_stage(0,0);e.rfm1_init(0);assert.equal(e.morph_get(10),3);assert.equal(e.morph_get(50),-1);assert.deepEqual(ctl(3),[-1,-1,100]);tap(10);assert(e.morph_get(7));e.rfm1_sim1_ctl_set(3,43);e.rfm1_sim1_ctl_set(4,91);e.rfm1_sim1_ctl_set(5,99);e.rfm1_sim1_ctl_set(6,80);run(2200);assert.equal(e.morph_get(50),43);assert(Math.abs(e.morph_get(35)-430)<4);assert.equal(e.morph_layer_get(3,19),91);assert(acc>100000);e.rfm1_sim1_ctl_set(3,100);run(1800);assert(e.morph_get(35)>990);e.rfm1_sim1_ctl_set(3,0);run(1800);assert(e.morph_get(35)<10);e.rfm1_sim1_ctl_set(3,63);run(900);assert(Math.abs(e.morph_get(35)-630)<4);tap(7);assert(e.rfm1_flash_dirty());e.rfm1_init(0);assert.equal(e.morph_get(50),63);assert.equal(e.morph_layer_get(3,19),91);assert.equal(e.morph_get(7),0);
// External MIDI via the standard packed ABI, incoming clock and CC.
e.morph_set(6,1);e.morph_set(15,1);e.rfm1_midi_in(0xfa<<8|15);assert(e.morph_get(7));for(let i=0;i<96;i++){e.rfm1_midi_in(0xf8<<8|15);run(20);}e.rfm1_midi_in(0xb0<<8|24<<16|64<<24|11);assert.equal(e.morph_get(50),50);e.rfm1_midi_in(0xfc<<8|15);assert(!e.morph_get(7));assert(!e.rfm1_midi_out_take(0));
console.log('PASS: manifest, all 34 ABI offsets, fixed memory, no imports, standard panel PLAY, four sim1 sliders, 43/100/0/63% latched coherence, nonzero stereo audio, SAVE restore, incoming MIDI transport and CC, no MIDI out');
// dump actual display, RGB565 big-endian
fs.writeFileSync('/tmp/morphogen-rfm1-screen.rgb565',Buffer.from(e.memory.buffer,p+148,240*240*2));
