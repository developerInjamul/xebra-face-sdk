import crypto from 'node:crypto';
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const REPO_ROOT = path.resolve(__dirname, '../..');
const PORTAL_DIR = path.join(REPO_ROOT, 'portal');
const EFFECTS_DIR = path.join(REPO_ROOT, 'effects/samples');

const SECRET = process.env.FAR_LICENSE_SECRET || 'xebra-license-v1-secret';
const PORT = Number(process.env.PORT || 8080);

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

function issueLicenseToken(appId, ttlSeconds = 30 * 24 * 3600, graceSeconds = 7 * 24 * 3600) {
  const now = Math.floor(Date.now() / 1000);
  const payload = `FAR1:${appId}:${now}:${now + ttlSeconds}:${graceSeconds}`;
  return `${payload}:${computeKeyedMac64(payload, SECRET)}`;
}

// In-memory modular-monolith store (swap with PostgreSQL + Redis in production)
export function createAppServer() {
  const users = new Map();
  const projects = [];
  const usageByProject = new Map();

  const sendJson = (res, code, data) => {
    res.statusCode = code;
    res.setHeader('Content-Type', 'application/json');
    res.end(JSON.stringify(data));
  };

  const readJson = (req) =>
    new Promise((resolve, reject) => {
      let raw = '';
      req.on('data', (c) => (raw += c));
      req.on('end', () => {
        try {
          resolve(JSON.parse(raw || '{}'));
        } catch (err) {
          reject(err);
        }
      });
    });

  return http.createServer(async (req, res) => {
    const url = (req.url || '/').split('?')[0];

    if (req.method === 'GET' && url === '/health') {
      return sendJson(res, 200, { status: 'ok', service: 'xebra-platform-api' });
    }

    // 1. Auth: Self-serve developer signup
    if (req.method === 'POST' && url === '/v1/auth/signup') {
      try {
        const { email, name } = await readJson(req);
        if (!email) return sendJson(res, 400, { error: 'email required' });
        const dev = { id: crypto.randomUUID(), email, name: name || email.split('@')[0], plan: 'starter' };
        users.set(email, dev);
        return sendJson(res, 201, dev);
      } catch {
        return sendJson(res, 400, { error: 'invalid json' });
      }
    }

    // 2. Projects & License Keys
    if (req.method === 'GET' && url === '/v1/projects') {
      return sendJson(res, 200, { projects });
    }

    if (req.method === 'POST' && url === '/v1/projects') {
      try {
        const { name, appId } = await readJson(req);
        if (!name || !appId) return sendJson(res, 400, { error: 'name and appId required' });
        const project = {
          id: crypto.randomUUID(),
          name,
          appId,
          licenseToken: issueLicenseToken(appId),
          monthlyQuotaFrames: 1_000_000,
          createdAt: new Date().toISOString(),
        };
        projects.push(project);
        usageByProject.set(project.id, 0);
        return sendJson(res, 201, project);
      } catch {
        return sendJson(res, 400, { error: 'invalid json' });
      }
    }

    // 3. Usage Metering & Billing Quota
    if (req.method === 'POST' && url === '/v1/usage/record') {
      try {
        const { projectId, frames } = await readJson(req);
        if (!usageByProject.has(projectId)) return sendJson(res, 404, { error: 'project not found' });
        const next = (usageByProject.get(projectId) || 0) + Number(frames || 1);
        usageByProject.set(projectId, next);
        return sendJson(res, 200, { projectId, totalFrames: next });
      } catch {
        return sendJson(res, 400, { error: 'invalid json' });
      }
    }

    if (req.method === 'GET' && url.startsWith('/v1/usage/')) {
      const id = url.slice('/v1/usage/'.length);
      if (!usageByProject.has(id)) return sendJson(res, 404, { error: 'project not found' });
      return sendJson(res, 200, { projectId: id, totalFrames: usageByProject.get(id) });
    }

    // 4. Effects CDN Catalog & Bundle Download
    if (req.method === 'GET' && url === '/v1/cdn/effects') {
      const files = fs.existsSync(EFFECTS_DIR)
        ? fs.readdirSync(EFFECTS_DIR).filter((f) => f.endsWith('.far')).sort()
        : [];
      return sendJson(res, 200, {
        effects: files.map((f) => ({ id: f, url: `/v1/cdn/effects/${f}` })),
      });
    }

    if (req.method === 'GET' && url.startsWith('/v1/cdn/effects/')) {
      const file = path.basename(url.slice('/v1/cdn/effects/'.length));
      const fullPath = path.join(EFFECTS_DIR, file);
      if (!fs.existsSync(fullPath)) return sendJson(res, 404, { error: 'effect not found' });
      res.statusCode = 200;
      res.setHeader('Content-Type', 'application/json');
      return res.end(fs.readFileSync(fullPath));
    }

    // 5. Static Developer Portal
    if (req.method === 'GET' && (url === '/' || url === '/index.html' || url === '/app.js' || url === '/styles.css')) {
      const rel = url === '/' ? 'index.html' : url.slice(1);
      const filePath = path.join(PORTAL_DIR, rel);
      if (fs.existsSync(filePath)) {
        const ext = path.extname(filePath);
        const ct = ext === '.html' ? 'text/html' : ext === '.js' ? 'application/javascript' : 'text/css';
        res.statusCode = 200;
        res.setHeader('Content-Type', ct);
        return res.end(fs.readFileSync(filePath));
      }
    }

    return sendJson(res, 404, { error: 'not found' });
  });
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const server = createAppServer();
  server.listen(PORT, () => {
    console.log(`Xebra Developer Platform listening on http://localhost:${PORT}`);
  });
}
