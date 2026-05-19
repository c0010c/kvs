'use strict';

const remoteVideo = document.querySelector('#remoteVideo');
const startButton = document.querySelector('#startButton');
const stopButton = document.querySelector('#stopButton');
const statusText = document.querySelector('#status');
const logText = document.querySelector('#log');

let ws = null;
let pc = null;

function log(message) {
  const time = new Date().toLocaleTimeString();
  logText.textContent += `[${time}] ${message}\n`;
  logText.scrollTop = logText.scrollHeight;
}

function setStatus(message) {
  statusText.textContent = message;
  log(message);
}

function signalingUrl() {
  const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
  return `${protocol}//${window.location.host}/ws?role=viewer`;
}

function createPeerConnection() {
  const peerConnection = new RTCPeerConnection({ iceServers: [] });

  peerConnection.addTransceiver('video', { direction: 'recvonly' });
  peerConnection.addTransceiver('audio', { direction: 'recvonly' });

  peerConnection.ontrack = (event) => {
    if (remoteVideo.srcObject !== event.streams[0]) {
      remoteVideo.srcObject = event.streams[0];
      setStatus('media playing');
    }
  };

  peerConnection.onicecandidate = (event) => {
    if (event.candidate && ws && ws.readyState === WebSocket.OPEN) {
      ws.send(JSON.stringify(event.candidate.toJSON()));
    }
  };

  peerConnection.onconnectionstatechange = () => {
    setStatus(`peer ${peerConnection.connectionState}`);
  };

  return peerConnection;
}

async function start() {
  startButton.disabled = true;
  stopButton.disabled = false;
  logText.textContent = '';

  pc = createPeerConnection();
  ws = new WebSocket(signalingUrl());

  ws.onopen = async () => {
    setStatus('signaling connected');
    const offer = await pc.createOffer();
    await pc.setLocalDescription(offer);
    ws.send(JSON.stringify(pc.localDescription));
  };

  ws.onmessage = async (event) => {
    const message = JSON.parse(event.data);

    if (message.type === 'status') {
      log(`device ${message.deviceConnected ? 'connected' : 'disconnected'}`);
      return;
    }

    if (message.type === 'answer') {
      await pc.setRemoteDescription(message);
      return;
    }

    if (message.candidate) {
      await pc.addIceCandidate(message);
    }
  };

  ws.onclose = () => {
    setStatus('signaling closed');
    stopButton.disabled = true;
    startButton.disabled = false;
  };

  ws.onerror = () => {
    setStatus('signaling error');
  };
}

function stop() {
  if (ws) {
    ws.close();
    ws = null;
  }
  if (pc) {
    pc.close();
    pc = null;
  }
  remoteVideo.srcObject = null;
  stopButton.disabled = true;
  startButton.disabled = false;
  setStatus('stopped');
}

startButton.addEventListener('click', () => {
  start().catch((err) => {
    setStatus(`error: ${err.message}`);
    startButton.disabled = false;
    stopButton.disabled = true;
  });
});

stopButton.addEventListener('click', stop);
