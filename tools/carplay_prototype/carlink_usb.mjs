import { getDeviceList } from 'usb';
import { setTimeout as delay } from 'node:timers/promises';

const claim = process.argv.includes('--claim');
const deadline = Date.now() + 18000;
let device;
while (!device && Date.now() < deadline) {
  const found = getDeviceList().filter(({ deviceDescriptor: d }) =>
    d.idVendor === 0x1314 && d.idProduct === 0x1521
  );
  if (found.length > 1) throw new Error('Un seul Carlinkit doit être branché');
  device = found[0];
  if (!device) await delay(350);
}
if (!device) throw new Error('Carlinkit 1314:1521 absent');

const descriptor = device.configDescriptor;
if (!descriptor || descriptor.bConfigurationValue !== 1) {
  throw new Error('Configuration USB attendue indisponible');
}
const matches = descriptor.interfaces.flat().filter(d =>
  d.bInterfaceNumber === 0 && d.bAlternateSetting === 0 &&
  d.bInterfaceClass === 0xff && d.bInterfaceSubClass === 0xf0 && d.bInterfaceProtocol === 0
);
const expected = [0x81, 0x01];
const endpoints = matches[0]?.endpoints ?? [];
if (matches.length !== 1 || endpoints.length !== 2 ||
    !expected.every(address => endpoints.some(e => e.bEndpointAddress === address &&
      (e.bmAttributes & 3) === 2 && [64, 512].includes(e.wMaxPacketSize)))) {
  throw new Error('Interface ou endpoints différents du profil Carlinkit attendu');
}

const summary = {
  vid: '1314', pid: '1521', configuration: 1, interface: 0, alternate: 0,
  usbClass: 'ff/f0/00', attributes: descriptor.bmAttributes,
  declaredMilliamps: descriptor.bMaxPower * 2,
  endpoints: endpoints.map(e => ({
    address: `0x${e.bEndpointAddress.toString(16).padStart(2, '0')}`,
    direction: e.bEndpointAddress & 0x80 ? 'IN' : 'OUT',
    type: 'bulk',
    maxPacketBytes: e.wMaxPacketSize
  }))
};

if (claim) {
  device.open();
  try {
    const intf = device.interface(0);
    intf.claim();
    try {
      if (!expected.every(address => intf.endpoint(address)?.transferType === 2)) {
        throw new Error('Endpoints bulk non accessibles à WinUSB');
      }
      summary.winUsbClaim = true;
    } finally {
      await new Promise((resolve, reject) => {
        intf.release(error => error ? reject(error) : resolve());
      });
    }
  } finally {
    device.close();
  }
}

console.log(JSON.stringify(summary, null, 2));
