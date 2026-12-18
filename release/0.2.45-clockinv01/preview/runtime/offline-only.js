/* Private offline packet: no WebMIDI/USB/HID enumeration or device opens. */
(()=>{const deny=()=>Promise.reject(new DOMException('Physical-device access is disabled in this private offline packet.','NotAllowedError'));
Object.defineProperty(navigator,'requestMIDIAccess',{value:deny,configurable:false});
for(const name of ['usb','hid']){const api=navigator[name];if(!api)continue;for(const method of ['requestDevice','getDevices'])Object.defineProperty(api,method,{value:deny,configurable:false});}
window.FM1_OFFLINE_PACKET=Object.freeze({firmware:9000245,deviceAccess:false});})();
