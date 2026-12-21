// SPDX-License-Identifier: GPL-3.0-only
// A held hardware key must be released before it belongs to a new page session.
export class KeyboardSession {
 constructor(){this.down=new Set();this.blocked=new Set();this.epoch=0;}
 press(event){
  if(!event.code)return true;
  if(this.blocked.has(event.code))return false;
  if(event.repeat&&!this.down.has(event.code)){this.blocked.add(event.code);return false;}
  this.down.add(event.code);return true;
 }
 release(event){this.down.delete(event.code);return !this.blocked.delete(event.code);}
 reset(){for(const code of this.down)this.blocked.add(code);this.epoch++;}
 blur(){this.down.clear();this.blocked.clear();this.epoch++;}
 current(epoch){return epoch===this.epoch;}
}
