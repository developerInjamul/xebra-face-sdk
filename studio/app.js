const state = {
  nodes: [{ id: 'node_1', type: 'sprite_2d', anchor: 'forehead', scale: 1.0, opacity: 1.0, enabled: true }],
  triggers: [],
};

function buildManifest() {
  return {
    version: 1,
    name: document.getElementById('effectName').value.trim() || 'Untitled Effect',
    signature: 'studio-draft',
    nodes: state.nodes,
    triggers: state.triggers,
  };
}

function render() {
  const nl = document.getElementById('nodeList');
  nl.innerHTML = '';
  for (const n of state.nodes) {
    const li = document.createElement('li');
    li.textContent = `${n.id}: ${n.type} @ ${n.anchor}`;
    nl.appendChild(li);
  }
  const tl = document.getElementById('trigList');
  tl.innerHTML = '';
  for (const t of state.triggers) {
    const li = document.createElement('li');
    li.textContent = `${t.id}: ${t.condition} -> ${t.target_node}`;
    tl.appendChild(li);
  }
  document.getElementById('jsonOut').textContent = JSON.stringify(buildManifest(), null, 2);
}

document.getElementById('addNodeBtn').addEventListener('click', () => {
  const idx = state.nodes.length + 1;
  state.nodes.push({
    id: `node_${idx}`,
    type: document.getElementById('nodeType').value,
    anchor: document.getElementById('nodeAnchor').value,
    scale: 1.0,
    opacity: 1.0,
    enabled: true,
  });
  render();
});

document.getElementById('addTrigBtn').addEventListener('click', () => {
  const target = document.getElementById('trigTarget').value.trim() || state.nodes[0]?.id || 'node_1';
  state.triggers.push({
    id: `trig_${state.triggers.length + 1}`,
    condition: document.getElementById('trigCond').value,
    threshold: 0.5,
    target_node: target,
    enable: true,
  });
  render();
});

document.getElementById('effectName').addEventListener('input', render);

document.getElementById('downloadBtn').addEventListener('click', () => {
  const blob = new Blob([JSON.stringify(buildManifest(), null, 2)], { type: 'application/json' });
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = 'studio_export.far';
  a.click();
});

render();
