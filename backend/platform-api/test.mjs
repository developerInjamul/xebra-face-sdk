import assert from 'node:assert/strict';
import { createAppServer } from './server.mjs';

const server = createAppServer();
await new Promise((resolve) => server.listen(0, resolve));
const { port } = server.address();
const base = `http://127.0.0.1:${port}`;

try {
  const health = await fetch(`${base}/health`).then((r) => r.json());
  assert.equal(health.status, 'ok');

  const signup = await fetch(`${base}/v1/auth/signup`, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ email: 'dev@example.com', name: 'Dev' }),
  }).then((r) => r.json());
  assert.equal(signup.email, 'dev@example.com');

  const proj = await fetch(`${base}/v1/projects`, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ name: 'DemoApp', appId: 'com.example.demo' }),
  }).then((r) => r.json());
  assert.ok(proj.licenseToken.startsWith('FAR1:com.example.demo:'));

  const usage = await fetch(`${base}/v1/usage/record`, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ projectId: proj.id, frames: 300 }),
  }).then((r) => r.json());
  assert.equal(usage.totalFrames, 300);

  const cdn = await fetch(`${base}/v1/cdn/effects`).then((r) => r.json());
  assert.equal(cdn.effects.length, 10);

  const portalHtml = await fetch(`${base}/`).then((r) => r.text());
  assert.ok(portalHtml.includes('Xebra Face AR Developer Portal'));

  console.log('All platform-api & portal smoke tests PASSED.');
} finally {
  server.close();
}
