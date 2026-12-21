import http from 'node:http';

const SECRET = process.env.FAR_LICENSE_SECRET || 'xebra-license-v1-secret';
const PORT = Number(process.env.PORT || 8081);

function computeKeyedMac64(payload, secret) {
  let hash = 14695981039346656037n;
  const prime = 1099511628211n;
  const mask64 = 0xffffffffffffffffn;
  for (const b of Buffer.from(secret, 'utf8')) {
    hash = ((hash ^ BigInt(b)) * prime) & mask64;
  }
  hash = ((hash ^ 0xffn) * prime) & mask64;
  for (const b of Buffer.from(payload, 'utf8')) {
    hash = ((hash ^ BigInt(b)) * prime) & mask64;
  }
  return hash.toString(16).padStart(16, '0');
}

function issueToken(appId, ttlSeconds = 30 * 24 * 3600, graceSeconds = 7 * 24 * 3600) {
  const now = Math.floor(Date.now() / 1000);
  const payload = `FAR1:${appId}:${now}:${now + ttlSeconds}:${graceSeconds}`;
  return `${payload}:${computeKeyedMac64(payload, SECRET)}`;
}

const server = http.createServer((req, res) => {
  res.setHeader('Content-Type', 'application/json');
  if (req.method === 'GET' && req.url === '/health') {
    res.end(JSON.stringify({ status: 'ok', service: 'xebra-license-service' }));
    return;
  }
  if (req.method === 'POST' && req.url === '/v1/license/issue') {
    let body = '';
    req.on('data', (c) => (body += c));
    req.on('end', () => {
      try {
        const { appId } = JSON.parse(body || '{}');
        if (!appId) {
          res.statusCode = 400;
          res.end(JSON.stringify({ error: 'appId required' }));
          return;
        }
        res.end(JSON.stringify({ token: issueToken(appId) }));
      } catch {
        res.statusCode = 400;
        res.end(JSON.stringify({ error: 'invalid json' }));
      }
    });
    return;
  }
  res.statusCode = 404;
  res.end(JSON.stringify({ error: 'not found' }));
});

server.listen(PORT, () => {
  console.log(`xebra-license-service listening on :${PORT}`);
});
