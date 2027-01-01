"""Render docs/assets/banner.png (2560x640) for the blenet README.

Uses an HTML/Canvas page with a 4x4 Bayer ordered-dither Blood crimson field and
sharp vector geometry, captured at 2x scale with Chrome/Chromium headless.
"""
import pathlib
import shutil
import subprocess
import sys
import tempfile

HTML = r"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>blenet banner</title>
<style>
  * { box-sizing: border-box; margin: 0; padding: 0; }
  html, body { width: 1280px; height: 320px; overflow: hidden; background: #140609; }
  .stage {
    position: relative;
    width: 1280px;
    height: 320px;
    overflow: hidden;
    background: #8d0d24;
    font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, 'Liberation Mono', monospace;
  }
  canvas#bg {
    position: absolute;
    inset: 0;
    width: 1280px;
    height: 320px;
    image-rendering: pixelated;
  }
  .left {
    position: absolute;
    left: 60px;
    top: 0;
    bottom: 0;
    display: flex;
    flex-direction: column;
    justify-content: center;
    gap: 14px;
    z-index: 2;
  }
  .eyebrow {
    font-size: 16px;
    font-weight: 600;
    letter-spacing: 0.06em;
    color: #ffd7dc;
    text-transform: uppercase;
  }
  .title {
    font-size: 92px;
    font-weight: 800;
    letter-spacing: -0.045em;
    line-height: 0.94;
    color: #ffffff;
  }
  .sub {
    font-size: 19px;
    font-weight: 500;
    color: #f8e8ea;
    letter-spacing: -0.01em;
    white-space: nowrap;
  }
  .meta {
    display: flex;
    gap: 12px;
    margin-top: 4px;
    font-size: 14px;
    font-weight: 600;
    color: #ffd0d6;
  }
  .meta span {
    padding: 3px 10px;
    border: 1.5px solid rgba(255, 215, 220, 0.35);
    border-radius: 4px;
    background: rgba(13, 17, 23, 0.28);
  }
  svg#art {
    position: absolute;
    right: 36px;
    top: 28px;
    width: 646px;
    height: 264px;
    z-index: 2;
  }
</style>
</head>
<body>
<div class="stage">
  <canvas id="bg" width="320" height="80"></canvas>

  <div class="left">
    <div class="eyebrow">OHMYMEX / BLENET</div>
    <div class="title">blenet</div>
    <div class="sub">ENet for Blood: reliable UDP networking</div>
    <div class="meta">
      <span>pure Blood</span>
      <span>no FFI</span>
      <span>MIT</span>
    </div>
  </div>

  <svg id="art" viewBox="0 0 646 264" xmlns="http://www.w3.org/2000/svg">
    <!-- Offset shadow for blenet Host card -->
    <rect x="14" y="34" width="238" height="206" rx="7" fill="#23060c"/>
    <!-- blenet Host card -->
    <rect x="6" y="26" width="238" height="206" rx="7" fill="#0d1117" stroke="#f5d5d9" stroke-width="2"/>
    <rect x="6" y="26" width="238" height="32" rx="5" fill="#161b22"/>
    <line x1="6" y1="58" x2="244" y2="58" stroke="#30363d" stroke-width="1.5"/>
    <text x="18" y="47" fill="#ff6b7c" font-size="12" font-weight="700" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">Host (blenet)</text>
    <circle cx="228" cy="42" r="4" fill="#ff4d61"/>

    <text x="18" y="88" fill="#9198a1" font-size="10.5" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">1</text>
    <text x="32" y="88" fill="#e6edf3" font-size="10.5" font-weight="600" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">Host.open(addr, config)</text>

    <text x="18" y="120" fill="#9198a1" font-size="10.5" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">2</text>
    <text x="32" y="120" fill="#e6edf3" font-size="10.5" font-weight="600" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">connect(to, 2, 0)</text>

    <rect x="8" y="135" width="234" height="30" fill="#211218"/>
    <rect x="8" y="135" width="3.5" height="30" fill="#ff4d61"/>
    <text x="18" y="154" fill="#ff6b7c" font-size="10.5" font-weight="700" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">3</text>
    <text x="32" y="154" fill="#ffffff" font-size="10.5" font-weight="700" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">send(peer, 0, data, .Reliable)</text>

    <text x="18" y="186" fill="#9198a1" font-size="10.5" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">4</text>
    <text x="32" y="186" fill="#e6edf3" font-size="10.5" font-weight="600" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">service(100)</text>

    <text x="18" y="214" fill="#8b949e" font-size="10.5" font-weight="500" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">UDP 127.0.0.1:0</text>

    <!-- UDP header badge above lanes -->
    <rect x="316" y="14" width="68" height="22" rx="4" fill="#0d1117" stroke="#ffd7dc" stroke-width="1.5"/>
    <text x="350" y="29" text-anchor="middle" fill="#ffd7dc" font-size="11" font-weight="700" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">UDP</text>

    <!-- Lane 1: CONNECT (blenet -> C) -->
    <line x1="244" y1="74" x2="444" y2="74" stroke="#23060c" stroke-width="5"/>
    <line x1="244" y1="72" x2="444" y2="72" stroke="#ffd7dc" stroke-width="2.2"/>
    <polygon points="454,72 442,65 442,79" fill="#ffd7dc"/>
    <rect x="294" y="59" width="112" height="24" rx="4" fill="#0d1117" stroke="#ff6b7c" stroke-width="1.8"/>
    <text x="350" y="75" text-anchor="middle" fill="#ffffff" font-size="10.5" font-weight="700" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">CONNECT</text>

    <!-- Lane 2: VERIFY_CONNECT (C -> blenet) -->
    <line x1="256" y1="118" x2="454" y2="118" stroke="#23060c" stroke-width="5"/>
    <line x1="256" y1="116" x2="454" y2="116" stroke="#f6f8fa" stroke-width="2.2"/>
    <polygon points="244,116 256,109 256,123" fill="#f6f8fa"/>
    <rect x="282" y="103" width="136" height="24" rx="4" fill="#f6f8fa" stroke="#0d1117" stroke-width="1.8"/>
    <text x="350" y="119" text-anchor="middle" fill="#0d1117" font-size="10.5" font-weight="800" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">VERIFY_CONNECT</text>

    <!-- Lane 3: SEND_RELIABLE (blenet -> C) -->
    <line x1="244" y1="162" x2="444" y2="162" stroke="#23060c" stroke-width="5"/>
    <line x1="244" y1="160" x2="444" y2="160" stroke="#ffd7dc" stroke-width="2.2"/>
    <polygon points="454,160 442,153 442,167" fill="#ffd7dc"/>
    <rect x="285" y="147" width="130" height="24" rx="4" fill="#0d1117" stroke="#ff6b7c" stroke-width="1.8"/>
    <text x="350" y="163" text-anchor="middle" fill="#ffffff" font-size="10.5" font-weight="700" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">SEND_RELIABLE</text>

    <!-- Lane 4: ACKNOWLEDGE (C -> blenet) -->
    <line x1="256" y1="206" x2="454" y2="206" stroke="#23060c" stroke-width="5"/>
    <line x1="256" y1="204" x2="454" y2="204" stroke="#f6f8fa" stroke-width="2.2"/>
    <polygon points="244,204 256,197 256,211" fill="#f6f8fa"/>
    <rect x="286" y="191" width="128" height="24" rx="4" fill="#f6f8fa" stroke="#0d1117" stroke-width="1.8"/>
    <text x="350" y="207" text-anchor="middle" fill="#0d1117" font-size="10.5" font-weight="800" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">ACKNOWLEDGE</text>

    <!-- Offset shadow for C enet_peer card -->
    <rect x="462" y="34" width="176" height="206" rx="7" fill="#23060c"/>
    <!-- C enet_peer card -->
    <rect x="454" y="26" width="176" height="206" rx="7" fill="#f6f8fa" stroke="#0d1117" stroke-width="2.5"/>
    <rect x="454" y="26" width="176" height="32" rx="5" fill="#e6eaef"/>
    <line x1="454" y1="58" x2="630" y2="58" stroke="#c8d1dc" stroke-width="1.5"/>
    <text x="466" y="47" fill="#b0122d" font-size="12" font-weight="800" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">enet_peer (C)</text>
    <circle cx="614" cy="42" r="4" fill="#b0122d"/>

    <text x="466" y="86" fill="#57606a" font-size="10.5" font-weight="600" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">listening 17300</text>
    <text x="466" y="114" fill="#1f2328" font-size="10.5" font-weight="700" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">connect peer=0</text>

    <rect x="464" y="128" width="156" height="58" rx="4" fill="#0d1117" stroke="#b0122d" stroke-width="1.8"/>
    <text x="474" y="149" fill="#ff6b7c" font-size="10.5" font-weight="700" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">recv ch=0</text>
    <text x="474" y="169" fill="#e6edf3" font-size="10.5" font-weight="600" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">len=13 flags=1</text>

    <text x="466" y="214" fill="#57606a" font-size="10.5" font-weight="600" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">enet 5aa1b68</text>
  </svg>
</div>

<script>
const canvas = document.getElementById('bg');
const ctx = canvas.getContext('2d');
const W = canvas.width, H = canvas.height;
const img = ctx.createImageData(W, H);
const bayer = [
  [0,  8,  2, 10],
  [12, 4, 14,  6],
  [3, 11,  1,  9],
  [15, 7, 13,  5],
];
const palette = [
  [26,  6, 11],
  [78,  8, 22],
  [136, 14, 36],
  [176, 18, 45],
  [208, 30, 56],
];
for (let y = 0; y < H; y++) {
  for (let x = 0; x < W; x++) {
    const nx = x / W;
    const ny = y / H;
    // Directional crimson ridge peaking behind the packet exchange, stepping down at the edges.
    const ridge = Math.sin(nx * 5.2 + 0.4) * 0.14 + Math.cos(nx * 11.5) * 0.06;
    const distEdge = Math.min(ny * 2.2, (1 - ny) * 2.2);
    let tone = 0.58 + nx * 0.28 + ridge - (1 - Math.min(1, distEdge)) * 0.34;
    // Darken the far left edge so the white title and chips keep sharp contrast.
    tone -= Math.max(0, 0.24 - nx) * 0.55;
    tone = Math.max(0, Math.min(1, tone));
    const scaled = tone * (palette.length - 1);
    const base = Math.floor(scaled);
    const frac = scaled - base;
    const thr = (bayer[y & 3][x & 3] + 0.5) / 16;
    const idx = Math.min(palette.length - 1, base + (frac > thr ? 1 : 0));
    const [r, g, b] = palette[idx];
    const p = (y * W + x) * 4;
    img.data[p] = r;
    img.data[p + 1] = g;
    img.data[p + 2] = b;
    img.data[p + 3] = 255;
  }
}
ctx.putImageData(img, 0, 0);
</script>
</body>
</html>
"""


def find_chrome() -> str:
    for name in ("google-chrome", "chromium", "chromium-browser"):
        found = shutil.which(name)
        if found:
            return found
    mac = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
    if pathlib.Path(mac).exists():
        return mac
    raise SystemExit("no Chrome/Chromium binary found")


def main() -> None:
    dest = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "docs/assets/banner.png").resolve()
    dest.parent.mkdir(parents=True, exist_ok=True)
    chrome = find_chrome()
    with tempfile.TemporaryDirectory(prefix="blenet-banner-") as tmp:
        html_path = pathlib.Path(tmp) / "banner.html"
        html_path.write_text(HTML, encoding="utf-8")
        subprocess.run(
            [
                chrome,
                "--headless=new",
                "--disable-gpu",
                "--hide-scrollbars",
                "--force-device-scale-factor=2",
                "--window-size=1280,320",
                f"--screenshot={dest}",
                html_path.as_uri(),
            ],
            check=True,
        )
    print(dest)


if __name__ == "__main__":
    main()
