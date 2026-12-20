// Video-only adapter for a USB AutoKit/CCPA receiver. The dongle owns CarPlay.

import { Console } from 'node:console';
import { createSocket } from 'node:dgram';

import { once } from 'node:events';
import { createInterface } from 'node:readline';



const diagnostics = new Console(process.stderr, process.stderr);
for (const level of ['log', 'info', 'debug', 'warn', 'error']) {
  const write = diagnostics[level].bind(diagnostics);
  diagnostics[level] = (...args) => {
    if (typeof args[0] === 'string' && args[0].startsWith('Unknown message type')) return;
    write(...args);
  };
}
globalThis.console = diagnostics;

const { DongleDriver, DEFAULT_CONFIG, Plugged, Unplugged, VideoData, AudioData, SendCommand, SendTouch, TouchAction } =

  await import('node-carplay/node');

const { webusb } = await import('usb');



if (process.argv.includes('--check')) {

  if (!DongleDriver || !DEFAULT_CONFIG || !Plugged || !Unplugged || !VideoData || !AudioData || !SendCommand || !SendTouch || !TouchAction || !webusb) {

    throw new Error('API node-carplay incomplète');

  }

  console.info('API node-carplay disponible. Identifiants USB pris en charge', DongleDriver.knownDevices);

} else {

  const dongle = new DongleDriver();
  const fpsArg = process.argv.find(arg => arg.startsWith('--fps='));
  const fps = fpsArg ? Number(fpsArg.slice(6)) : 30;
  if (!Number.isInteger(fps) || fps < 10 || fps > 60) throw new Error('Cadence demandée hors limites');
  const audioArg = process.argv.find(arg => arg.startsWith('--pcm='));
  const audioMatch = /^--pcm=(\d{1,5}):([0-9a-f]{32})$/.exec(audioArg ?? '');
  if (audioArg && (!audioMatch || Number(audioMatch[1]) < 1024 || Number(audioMatch[1]) > 65535)) {
    throw new Error('Canal PCM local invalide');
  }
  const audioSocket = audioMatch ? createSocket('udp4') : undefined;
  const audioPort = audioMatch ? Number(audioMatch[1]) : 0;
  const audioToken = audioMatch ? Buffer.from(audioMatch[2], 'hex') : undefined;
  let audioLogged = false;
  audioSocket?.on('error', () => console.error('Erreur du canal PCM local'));

  let timer;

  let stopping = false;

  let queued = 0;

  let sawVideo = false;
  let phoneReady = false;
  let finger;

  const maxQueue = 4 * 1024 * 1024;

  const config = {

    ...DEFAULT_CONFIG, width: 800, height: 480, fps, micType: 'box'

  };



  async function stop(code, message) {

    if (stopping) return;

    stopping = true;

    clearInterval(timer);

    if (message) console.info(message);
    if (audioSocket) {
      try { audioSocket.close(); } catch { /* No PCM datagram has been sent yet. */ }
    }

    const deadline = setTimeout(() => process.exit(code), 3000);

    deadline.unref();

    try { await releaseFinger(); } catch { /* Device may already be unplugged. */ }
    try { await dongle.close(); } catch { /* Device may already be unplugged. */ }

    if (!process.stdout.destroyed && process.stdout.writableLength) {

      await Promise.race([once(process.stdout, 'drain').catch(() => {}), new Promise(r => setTimeout(r, 800))]);

    }

    process.exit(code);

  }

  function relayAudio(message) {
    if (!audioSocket || !message.data?.length) return;
    const rate = message.decodeType === 4 ? 48000 :
      message.decodeType === 1 || message.decodeType === 2 ? 44100 : 0;
    if (!rate) return;
    const pcm = Buffer.from(message.data.buffer, message.data.byteOffset, message.data.byteLength);
    if (pcm.length % 4) return;
    const header = Buffer.alloc(20);
    audioToken.copy(header);
    header.writeUInt32LE(rate, 16);
    if (!audioLogged) {
      audioLogged = true;
      console.info('Premières données PCM stéréo du récepteur');
    }
    for (let offset = 0; offset < pcm.length; offset += 4096) {
      if (audioSocket.getSendQueueSize() >= 32768) break;
      audioSocket.send([header, pcm.subarray(offset, offset + 4096)], audioPort, '127.0.0.1');
    }
  }

  async function releaseFinger() {
    if (!finger) return;
    const { x, y } = finger;
    finger = undefined;
    if (!await dongle.send(new SendTouch(x, y, TouchAction.Up))) {
      throw new Error('Relâchement tactile en échec');
    }
  }

  async function receiveTouches() {
    const input = createInterface({ input: process.stdin, crlfDelay: Infinity });
    const actions = [TouchAction.Down, TouchAction.Up, TouchAction.Move];
    for await (const line of input) {
      if (stopping) break;
      const match = /^([012]) (\d{1,3}) (\d{1,3})$/.exec(line);
      if (!match) continue;
      const [, action, px, py] = match.map(Number);
      if (!phoneReady || px >= config.width || py >= config.height) continue;
      if (action === 0) await releaseFinger();
      else if (!finger) continue;
      const x = px / (config.width - 1);
      const y = py / (config.height - 1);
      finger = action === 1 ? undefined : { x, y };
      if (!await dongle.send(new SendTouch(x, y, actions[action]))) {
        throw new Error('Événement tactile en échec');
      }
    }
    await stop(0);
  }


  process.on('SIGINT', () => void stop(0, 'Arrêt demandé'));

  process.on('SIGTERM', () => void stop(0));

  process.stdout.on('error', () => void stop(0));

  dongle.on('failure', () => void stop(1, 'Perte de la liaison USB avec le récepteur'));

  dongle.on('message', message => {

    if (stopping) return;

    if (message instanceof Plugged) {
      phoneReady = true;

      clearInterval(timer);

      console.info('Téléphone connecté au récepteur');

      const interval = config.phoneConfig?.[message.phoneType]?.frameInterval;

      if (interval > 0) timer = setInterval(() => {

        void dongle.send(new SendCommand('frame')).catch(() => stop(1, 'Demande de trame en échec'));

      }, interval);

    } else if (message instanceof Unplugged) {
      phoneReady = false;
      finger = undefined;

      void stop(sawVideo ? 0 : 1, 'Téléphone déconnecté');

    } else if (message instanceof AudioData) {
      relayAudio(message);

    } else if (message instanceof VideoData && message.data.length) {

      if (!sawVideo) console.info('Premières données vidéo du récepteur');

      sawVideo = true;

      queued += message.data.length;

      if (queued > maxQueue) {

        void stop(1, 'Le transcodeur ne suit plus le débit du récepteur');

        return;

      }

      process.stdout.write(message.data, () => { queued -= message.data.length; });

    }

  });



  try {

    // Without a host heartbeat the dongle reboots about every 13 s and is absent
    // for about 4 s, so one lookup is not enough.
    const until = Date.now() + 20000;

    let device;

    for (;;) {

      try {

        device = await webusb.requestDevice({ filters: DongleDriver.knownDevices });

        await device.open();

        break;

      } catch (error) {

        if (Date.now() > until) throw error;

        await new Promise(r => setTimeout(r, 500));

      }

    }

    await dongle.initialise(device);

    await dongle.start(config);

    console.info('Récepteur prêt. Connecter l’iPhone au dongle.');
    if (process.argv.includes('--touch-stdin')) {
      void receiveTouches().catch(() => stop(1, 'Envoi tactile au récepteur en échec'));
    }

  } catch (error) {

    await stop(1, String(error));

  }

}

