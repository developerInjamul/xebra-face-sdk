async function refresh() {
  const projRes = await fetch('/v1/projects').then((r) => r.json());
  const listEl = document.getElementById('projectsList');
  listEl.innerHTML = '';
  for (const p of projRes.projects || []) {
    const div = document.createElement('div');
    div.style.marginTop = '12px';
    div.innerHTML = `<strong>${p.name}</strong> (${p.appId})<code>${p.licenseToken}</code>`;
    listEl.appendChild(div);
    document.getElementById('quickstartCode').textContent =
      `val engine = FaceArEngine(licenseToken = "${p.licenseToken}")`;
  }

  const effRes = await fetch('/v1/cdn/effects').then((r) => r.json());
  const effEl = document.getElementById('effectsList');
  effEl.innerHTML = '';
  for (const e of effRes.effects || []) {
    const li = document.createElement('li');
    li.innerHTML = `<a href="${e.url}" target="_blank" style="color:#58a6ff">${e.id}</a>`;
    effEl.appendChild(li);
  }
}

document.getElementById('createBtn').addEventListener('click', async () => {
  const name = document.getElementById('projName').value.trim();
  const appId = document.getElementById('appId').value.trim();
  if (!name || !appId) return;
  await fetch('/v1/projects', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ name, appId }),
  });
  await refresh();
});

refresh();
