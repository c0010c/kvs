'use strict';

const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const { URL } = require('node:url');
const WebSocket = require('ws');

const PUBLIC_DIR = path.join(__dirname, 'public');
const DEFAULT_PORT = Number.parseInt(process.env.PORT || '8080', 10);
const DEFAULT_HOST = process.env.HOST || '127.0.0.1';

const MIME_TYPES = new Map([
  ['.css', 'text/css; charset=utf-8'],
  ['.html', 'text/html; charset=utf-8'],
  ['.js', 'application/javascript; charset=utf-8'],
]);

function contentType(filePath) {
  return MIME_TYPES.get(path.extname(filePath)) || 'application/octet-stream';
}

function resolvePublicPath(requestPath) {
  const pathname = decodeURIComponent(requestPath.split('?')[0]);
  const relativePath = pathname === '/' ? 'index.html' : pathname.replace(/^\/+/, '');
  const filePath = path.normalize(path.join(PUBLIC_DIR, relativePath));

  if (!filePath.startsWith(PUBLIC_DIR)) {
    return null;
  }

  return filePath;
}

function sendStatus(viewer, device) {
  if (viewer && viewer.readyState === WebSocket.OPEN) {
    viewer.send(JSON.stringify({
      type: 'status',
      deviceConnected: Boolean(device && device.readyState === WebSocket.OPEN),
    }));
  }
}

function createServer() {
  const peers = {
    viewer: null,
    device: null,
  };

  const server = http.createServer((req, res) => {
    const filePath = resolvePublicPath(req.url || '/');
    if (!filePath) {
      res.writeHead(403);
      res.end('Forbidden');
      return;
    }

    fs.readFile(filePath, (err, data) => {
      if (err) {
        res.writeHead(err.code === 'ENOENT' ? 404 : 500);
        res.end(err.code === 'ENOENT' ? 'Not found' : 'Internal server error');
        return;
      }

      res.writeHead(200, { 'content-type': contentType(filePath) });
      res.end(data);
    });
  });

  const wss = new WebSocket.Server({ noServer: true });

  server.on('upgrade', (req, socket, head) => {
    const url = new URL(req.url || '/', `http://${req.headers.host || '127.0.0.1'}`);
    const role = url.searchParams.get('role');
    console.log(`upgrade ${url.pathname} role=${role || '(none)'} protocol=${req.headers['sec-websocket-protocol'] || '(none)'}`);

    if (url.pathname !== '/ws' || (role !== 'viewer' && role !== 'device')) {
      console.log('rejecting websocket upgrade');
      socket.write('HTTP/1.1 400 Bad Request\r\n\r\n');
      socket.destroy();
      return;
    }

    wss.handleUpgrade(req, socket, head, (ws) => {
      ws.role = role;
      wss.emit('connection', ws);
    });
  });

  wss.on('connection', (ws) => {
    const oldPeer = peers[ws.role];
    if (oldPeer && oldPeer.readyState === WebSocket.OPEN) {
      oldPeer.close(1000, 'replaced by a new local example client');
    }

    peers[ws.role] = ws;
    console.log(`${ws.role} connected`);
    sendStatus(peers.viewer, peers.device);

    ws.on('message', (data) => {
      const targetRole = ws.role === 'viewer' ? 'device' : 'viewer';
      const target = peers[targetRole];
      if (target && target.readyState === WebSocket.OPEN) {
        target.send(data.toString());
      }
    });

    ws.on('close', () => {
      console.log(`${ws.role} disconnected`);
      if (peers[ws.role] === ws) {
        peers[ws.role] = null;
      }
      sendStatus(peers.viewer, peers.device);
    });

    if (ws.role === 'viewer') {
      sendStatus(peers.viewer, peers.device);
    }
  });

  return {
    server,
    wss,
    close(callback) {
      for (const peer of Object.values(peers)) {
        if (peer) {
          peer.close();
        }
      }
      wss.close(() => server.close(callback));
    },
  };
}

if (require.main === module) {
  const app = createServer();
  app.server.listen(DEFAULT_PORT, DEFAULT_HOST, () => {
    const address = app.server.address();
    const displayHost = address.address === '0.0.0.0' ? '127.0.0.1' : address.address;
    console.log(`Local viewer signaling server: http://${displayHost}:${address.port}/`);
    console.log(`Viewer WebSocket: ws://${displayHost}:${address.port}/ws?role=viewer`);
    console.log(`Device WebSocket: ws://${displayHost}:${address.port}/ws?role=device`);
  });

  process.on('SIGINT', () => {
    app.close(() => process.exit(0));
  });
}

module.exports = { createServer };
