# Xebra Effect Studio (Beta)

Visual, no-code `.far` v1 editor for designers.

## Run Locally

```bash
python3 -m http.server 8090 --directory studio
```

Open `http://localhost:8090`, build nodes & triggers, click **Download .far**, and validate through the exact same compiler/validator used by the SDK:

```bash
./build/host-release-shared/far_effect_tool ~/Downloads/studio_export.far
```
