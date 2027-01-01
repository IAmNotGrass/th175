import test from 'node:test';
import assert from 'node:assert/strict';
import {launcherInput} from '../web/launcher-input.mjs';

function harness() {
  const events=[], timers=new Set();
  const input=launcherInput((code, down)=>events.push((down?'+':'-')+code),{
    setTimeout(fn){timers.add(fn);return fn;},
    clearTimeout(fn){timers.delete(fn);},
  });
  const drain=()=>{for(const fn of timers){timers.delete(fn);fn();}};
  return {events, input, drain};
}

test('diagonal, neutral and overlapping keyboard owners',()=>{
  const {input, events}=harness();
  input.keyboard('ArrowUp',true);
  const m={joystickX:-22000,joystickY:-22000,fireEnabled:true,focusEnabled:true};
  input.controls(m);input.controls(m);input.cancelTouch();
  assert.deepEqual(events,['+ArrowUp','+KeyX','+KeyZ','+ArrowLeft','-KeyX','-KeyZ','-ArrowLeft']);
  input.keyboard('ArrowUp',false);
  input.controls({joystickX:1,joystickY:4});
  assert.equal(events.at(-1),'-ArrowUp');
});

test('invalid keys and obsolete contacts do not get held after clearing',()=>{
  const {input,events,drain}=harness();
  for(const code of [null,{},'KeyZ!',''])input.keyboard(code,true);
  input.direct({type:'down',id:-4,x:.3,y:.4});
  input.clear();
  input.direct({type:'move',id:-4,x:.9,y:.9});
  input.direct({type:'up',id:-4});
  drain();
  assert.deepEqual(events,[]);
});

test('repeated snapshots do not repeat bomb and escape, even after cancellation',()=>{
  const {input, events, drain}=harness();
  const m={bombSerial:1,escapeSerial:1};
  input.controls(m);input.controls(m);input.cancelTouch();input.controls(m);drain();
  assert.deepEqual(events,['+KeyC','+Escape','-KeyC','-Escape']);
  input.controls({...m,bombSerial:2});drain();
  assert.deepEqual(events.slice(-2),['+KeyC','-KeyC']);
});

test('direct movement and held absorption are independent of snapshots and pulses',()=>{
  const {input, events, drain}=harness();
  input.direct({type:'down',id:-1,x:.5,y:.5});
  input.direct({type:'move',id:-1,x:.7,y:.5});
  input.direct({type:'down',id:-2,x:.8,y:.7});
  input.controls({bombSerial:1});drain();
  input.direct({type:'up',id:-1});
  input.direct({type:'up',id:-2});
  assert.deepEqual(events,['+ArrowRight','+KeyC','-ArrowRight','-KeyC']);
});

test('tap confirms once, drag cancellation and blur release all keys',()=>{
  const {input,events,drain}=harness();
  const down={type:'down',id:0,x:.5,y:.5};
  input.direct(down);input.direct({type:'up',id:0});drain();
  input.direct(down);input.direct({...down,type:'move',y:.6});
  input.keyboard('KeyX',true);input.clear();input.direct({type:'up',id:0});drain();
  assert.deepEqual(events,['+KeyZ','-KeyZ','+ArrowDown','+KeyX','-ArrowDown','-KeyX']);
});

test('fighting masks override toggles and D shares Z with A',()=>{
  const {input,events,drain}=harness();
  for(const actionButtons of [0,1,9,8,10,6,0]){
    input.controls({controls:{actionButtons,fireEnabled:true,focusEnabled:true,bombSerial:1}});
  }
  drain();
  assert.deepEqual(events,['+KeyZ','+ArrowUp','+KeyX','-KeyZ','-ArrowUp','+KeyC','-KeyX','-KeyC']);
});

test('button C stays down until the last owner releases it',()=>{
  const {input,events}=harness();
  input.controls({actionButtons:4});
  input.direct({type:'down',id:1,x:.1,y:.1});
  input.direct({type:'down',id:2,x:.6,y:.2});
  input.direct({type:'up',id:2});
  input.keyboard('KeyC',true);
  input.direct({type:'cancel'});
  assert.deepEqual(events,['+KeyC']);
  input.clearKeyboard();
  assert.deepEqual(events,['+KeyC','-KeyC']);
});

test('radial dead zone, direct sensitivity and stick restoration',()=>{
  const {input,events}=harness();
  input.controls({joystickX:4700,joystickY:-4700,touchSensitivity:100});
  input.direct({type:'down',id:4,x:.2,y:.3});
  input.direct({type:'move',id:4,x:.19,y:.3});
  assert.deepEqual(events,['+ArrowRight','+ArrowUp','-ArrowRight','-ArrowUp']);
  for (const touchSensitivity of [200,300]) input.controls({joystickX:12000,joystickY:0,touchSensitivity});
  input.direct({type:'up',id:4});
  input.cancelTouch();
  assert.deepEqual(events.slice(4),['+ArrowLeft','-ArrowLeft','+ArrowRight','-ArrowRight']);
});

test('sensitivity outside 100–300 is rejected and never moves the stick',()=>{
  const {input,events}=harness();
  for (const touchSensitivity of [50,301,NaN,'200']) assert.throws(()=>input.controls({touchSensitivity}),/Invalid touch sensitivity/);
  for (const touchSensitivity of [100,300]) input.controls({joystickX:7000,joystickY:0,touchSensitivity});
  assert.deepEqual(events,['+ArrowRight']);
});

// TOUCH-09. The game reads the held keys every frame; while it blocks movement (a hit, a fall
// back to the stage, a scene change) the launcher keeps sending the same snapshot and the same
// contact keeps moving. A th175 drag is relative to where the finger went down, not to the
// character, so there is no target to rebuild when movement is allowed again.
test('held contact keeps its keys through blocked frames until release',()=>{
  const {input,events,drain}=harness();
  input.controls({joystickX:20000,joystickY:0,actionButtons:2});
  for(let frame=0;frame<120;frame++)input.controls({joystickX:20000,joystickY:0,actionButtons:2});
  drain();
  assert.deepEqual(events,['+KeyX','+ArrowRight']);
  input.direct({type:'down',id:3,x:.5,y:.5});
  input.direct({type:'move',id:3,x:.4,y:.5});
  for(let frame=0;frame<120;frame++){
    input.controls({joystickX:20000,joystickY:0,actionButtons:2});
    input.direct({type:'move',id:3,x:.4-frame/1e4,y:.5});
  }
  drain();
  assert.deepEqual(events.slice(2),['-ArrowRight','+ArrowLeft']);
  input.direct({type:'move',id:3,x:.6,y:.5});
  input.direct({type:'up',id:3});
  input.controls({actionButtons:0});
  assert.deepEqual(events.slice(4),['-ArrowLeft','+ArrowRight','-KeyX','-ArrowRight']);
});

test('a rejected counter does not reset the last accepted action sequence',()=>{
  const {input,events,drain}=harness();
  input.controls({bombSerial:1});
  drain();
  input.controls({actionButtons:0,bombSerial:-1});
  input.controls({bombSerial:1});
  drain();
  assert.deepEqual(events,['+KeyC','-KeyC']);
  input.controls({bombSerial:2});
  drain();
  assert.deepEqual(events,['+KeyC','-KeyC','+KeyC','-KeyC']);
});

test('a release without a move still classifies its final displacement',()=>{
  const {input,events,drain}=harness();
  input.direct({type:'down',id:7,x:.5,y:.5});
  input.direct({type:'up',id:7,x:.85,y:.5});
  drain();
  assert.deepEqual(events,[]);
});

test('a short, missing or invalid final position preserves a tap',()=>{
  for(const release of [{x:.501,y:.5},{},{x:.85},{x:.85,y:NaN}]){
    const {input,events,drain}=harness();
    input.direct({type:'down',id:7,x:.5,y:.5});
    input.direct({type:'up',id:7,...release});
    drain();
    assert.deepEqual(events,['+KeyZ','-KeyZ']);
  }
});

test('a prior drag that returns to the origin is never a tap',()=>{
  const {input,events,drain}=harness();
  input.direct({type:'down',id:7,x:.5,y:.5});
  input.direct({type:'move',id:7,x:.85,y:.5});
  input.direct({type:'up',id:7,x:.5,y:.5});
  drain();
  assert.deepEqual(events,['+ArrowRight','-ArrowRight']);
});
