const assert = require('node:assert/strict');
const http = require('node:http');
const test = require('node:test');
const WebSocket = require('ws');

const { createServer } = require('../server');

function listen(app) {
  return new Promise((resolve, reject) => {
    app.server.once('error', reject);
    app.server.listen(0, '127.0.0.1', () => {
      app.server.off('error', reject);
      resolve(app.server.address().port);
    });
  });
}

function close(app) {
  return new Promise((resolve) => app.close(resolve));
}

function request(port, path) {
  return new Promise((resolve, reject) => {
    const req = http.get({ host: '127.0.0.1', port, path }, (res) => {
      let body = '';
      res.setEncoding('utf8');
      res.on('data', (chunk) => {
        body += chunk;
      });
      res.on('end', () => resolve({ statusCode: res.statusCode, headers: res.headers, body }));
    });
    req.on('error', reject);
  });
}

function connect(port, role) {
  return new Promise((resolve, reject) => {
    const ws = new WebSocket(`ws://127.0.0.1:${port}/ws?role=${role}`);
    ws.once('open', () => resolve(ws));
    ws.once('error', reject);
  });
}

function nextJson(ws, predicate = () => true) {
  return new Promise((resolve) => {
    const handler = (data) => {
      const message = JSON.parse(data.toString());
      if (predicate(message)) {
        ws.off('message', handler);
        resolve(message);
      }
    };
    ws.on('message', handler);
  });
}

test('serves the viewer page from /', async () => {
  const app = createServer();
  const port = await listen(app);
  test.after(async () => close(app));

  const response = await request(port, '/');

  assert.equal(response.statusCode, 200);
  assert.match(response.headers['content-type'], /text\/html/);
  assert.match(response.body, /开始拉流/);
});

test('rejects websocket clients without a valid role', async () => {
  const app = createServer();
  const port = await listen(app);
  test.after(async () => close(app));

  await assert.rejects(
    new Promise((resolve, reject) => {
      const ws = new WebSocket(`ws://127.0.0.1:${port}/ws?role=bad`);
      ws.once('open', () => {
        ws.close();
        resolve();
      });
      ws.once('error', reject);
      ws.once('close', (code) => {
        reject(new Error(`closed:${code}`));
      });
    }),
    /Unexpected server response: 400/,
  );
});

test('relays viewer and device signaling messages', async () => {
  const app = createServer();
  const port = await listen(app);
  test.after(async () => close(app));

  const viewer = await connect(port, 'viewer');
  const device = await connect(port, 'device');
  test.after(() => viewer.close());
  test.after(() => device.close());

  await nextJson(viewer, (message) => message.type === 'status' && message.deviceConnected === true);

  const offer = { type: 'offer', sdp: 'v=0\r\n' };
  const answer = { type: 'answer', sdp: 'v=0\r\n' };
  const deviceGotOffer = nextJson(device, (message) => message.type === 'offer');
  viewer.send(JSON.stringify(offer));
  assert.deepEqual(await deviceGotOffer, offer);

  const viewerGotAnswer = nextJson(viewer, (message) => message.type === 'answer');
  device.send(JSON.stringify(answer));
  assert.deepEqual(await viewerGotAnswer, answer);
});

test('notifies the viewer when the device disconnects', async () => {
  const app = createServer();
  const port = await listen(app);
  test.after(async () => close(app));

  const viewer = await connect(port, 'viewer');
  const device = await connect(port, 'device');
  test.after(() => viewer.close());

  await nextJson(viewer, (message) => message.type === 'status' && message.deviceConnected === true);
  const disconnected = nextJson(viewer, (message) => message.type === 'status' && message.deviceConnected === false);
  device.close();

  assert.equal((await disconnected).deviceConnected, false);
});
