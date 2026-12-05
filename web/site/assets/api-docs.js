// Copy buttons + scroll spy for the migrated API reference pages.
(() => {
  document.querySelectorAll('.code').forEach((box) => {
    const btn = box.querySelector('.copy');
    const code = box.querySelector('code');
    if (!btn || !code) return;
    btn.addEventListener('click', async () => {
      const text = code.textContent;
      try {
        await navigator.clipboard.writeText(text);
      } catch {
        const ta = document.createElement('textarea');
        ta.value = text;
        document.body.appendChild(ta);
        ta.select();
        document.execCommand('copy');
        ta.remove();
      }
      btn.textContent = '已复制';
      btn.classList.add('done');
      setTimeout(() => { btn.textContent = '复制'; btn.classList.remove('done'); }, 1400);
    });
  });

  const links = [...document.querySelectorAll('.api-toc a[href^="#"]')];
  const targets = links
    .map((a) => ({ a, el: document.getElementById(a.getAttribute('href').slice(1)) }))
    .filter((x) => x.el);
  if (!targets.length) return;

  const update = () => {
    const y = window.scrollY + 110;
    let active = targets[0];
    for (const t of targets) if (t.el.offsetTop <= y) active = t;
    links.forEach((a) => a.classList.toggle('on', a === active.a));
  };
  window.addEventListener('scroll', update, { passive: true });
  update();
})();