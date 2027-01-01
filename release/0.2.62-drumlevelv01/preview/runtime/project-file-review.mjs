// SPDX-License-Identifier: GPL-3.0-only
import {decodeImage,MAX_IMAGE} from './project-image.mjs';
export class ProjectFileReview{
 #serial=0;#review=null;#image=null;
 clear(){++this.#serial;this.#review=null;this.#image=null;}
 async read(file){
  this.clear();const serial=this.#serial;
  if(!file||!Number.isInteger(file.size)||file.size<228||file.size>MAX_IMAGE)throw Error('Choose a complete browser project image within '+MAX_IMAGE+' bytes.');
  const buffer=await file.arrayBuffer();if(serial!==this.#serial)return null;
  if(!(buffer instanceof ArrayBuffer)||buffer.byteLength!==file.size)throw Error('Project file changed or could not be read completely.');
  const image=new Uint8Array(buffer).slice(),state=decodeImage(image);
  const review=Object.freeze({name:String(file.name??'Browser project').slice(0,160),bytes:image.length,currentObjects:state.current.filter(v=>v!==null).length,previousObjects:state.previous.filter(v=>v!==null).length,banks:!!state.banks});
  this.#image=image;this.#review=review;return review;
 }
 bytes(review){if(!review||review!==this.#review)throw Error('Project file review expired. Choose the file again.');return this.#image.slice();}
}
