import io
import re

PAGES = {
    'canvas_api.html': 'canvas',
    'shape_api.html': 'shape',
    'window_api.html': 'window',
}

# A bottom bar avoids fighting the legacy fixed navbar (64px, z-index 1000).
BANNER = (
    '<div id="pa2d-migrate-banner" style="position:fixed;left:0;right:0;bottom:0;z-index:99999;'
    'background:#0b0c10;color:#cbd5e1;font:13px/1.6 system-ui,-apple-system,sans-serif;'
    'padding:9px 46px 9px 14px;text-align:center;border-top:1px solid #1e232b;box-shadow:0 -8px 24px rgba(0,0,0,.35)">'
    '此页已迁移到新版文档：<a href="/new/docs/api/{slug}.html" '
    'style="color:#6ee7f9;text-decoration:none">prismarch.cn/new/docs/api/{slug}.html</a>'
    ' · 旧版地址继续可用'
    '<button onclick="document.getElementById(\'pa2d-migrate-banner\').remove()" '
    'style="position:absolute;right:12px;top:50%;transform:translateY(-50%);background:none;border:0;'
    'color:#6b7482;font-size:16px;cursor:pointer;line-height:1" aria-label="关闭">×</button></div>'
    '<style>body{{padding-bottom:96px !important}}</style>'
)

for name, slug in PAGES.items():
    path = '/home/prismarch/page/' + name
    with io.open(path, encoding='utf-8') as f:
        html = f.read()
    html = re.sub(r'<div id="pa2d-migrate-banner".*?</div>', '', html, flags=re.S)
    html = re.sub(r'<style>body\{padding-bottom:54px !important\}</style>', '', html)
    if 'pa2d-migrate-banner' in html:
        print('still present, skipping', name)
        continue
    i = html.rfind('</body>')
    if i < 0:
        print('no body close', name)
        continue
    html = html[:i] + BANNER.format(slug=slug) + html[i:]
    with io.open(path, 'w', encoding='utf-8') as f:
        f.write(html)
    print('patched', name)