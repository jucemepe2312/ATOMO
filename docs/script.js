(() => {
  const root = document.documentElement;
  const themeToggle = document.getElementById('theme-toggle');
  const themeIcon = document.getElementById('theme-icon');
  const seedButtons = document.querySelectorAll('[data-seed-choice]');
  const filterChips = document.querySelectorAll('[data-filter]');
  const particleCards = document.querySelectorAll('.particle-card');
  const distroTabs = document.querySelectorAll('[data-distro]');
  const distroPanels = document.querySelectorAll('[data-distro-panel]');
  const snackbar = document.getElementById('snackbar');
  const snackbarText = document.getElementById('snackbar-text');
  

  let snackbarTimer = null;

  function showSnackbar(message) {
    snackbarText.textContent = message;
    snackbar.classList.add('is-visible');
    clearTimeout(snackbarTimer);
    snackbarTimer = setTimeout(() => {
      snackbar.classList.remove('is-visible');
    }, 2600);
  }

  // --- Theme Mode (Light / Dark) ---
  function applyTheme(theme) {
    root.setAttribute('data-theme', theme);
    themeIcon.textContent = theme === 'dark' ? 'light_mode' : 'dark_mode';
    localStorage.setItem('atomo-theme', theme);
  }

  const savedTheme = localStorage.getItem('atomo-theme');
  const prefersDark = window.matchMedia('(prefers-color-scheme: dark)').matches;
  applyTheme(savedTheme || (prefersDark ? 'dark' : 'light'));

  themeToggle.addEventListener('click', () => {
    const next = root.getAttribute('data-theme') === 'dark' ? 'light' : 'dark';
    applyTheme(next);
  });

  // --- Material You Seed Palette ---
  function applySeed(seed) {
    root.setAttribute('data-seed', seed);
    seedButtons.forEach((btn) => {
      btn.setAttribute('aria-pressed', btn.dataset.seedChoice === seed ? 'true' : 'false');
    });
    localStorage.setItem('atomo-seed', seed);
  }

  const savedSeed = localStorage.getItem('atomo-seed');
  if (savedSeed) {
    applySeed(savedSeed);
  }

  seedButtons.forEach((btn) => {
    btn.addEventListener('click', () => {
      applySeed(btn.dataset.seedChoice);
      showSnackbar(`Paleta "${btn.getAttribute('title')}" aplicada`);
    });
  });

  // --- Particle Category Filter ---
  filterChips.forEach((chip) => {
    chip.addEventListener('click', () => {
      const target = chip.dataset.filter;
      filterChips.forEach((c) => {
        const active = c === chip;
        c.classList.toggle('is-active', active);
        c.setAttribute('aria-selected', active ? 'true' : 'false');
      });

      particleCards.forEach((card) => {
        const show = target === 'all' || card.dataset.category === target;
        card.classList.toggle('is-hidden', !show);
      });
    });
  });

  // --- Distro Segmented Tabs ---
  distroTabs.forEach((tab) => {
    tab.addEventListener('click', () => {
      const target = tab.dataset.distro;
      distroTabs.forEach((t) => {
        const active = t === tab;
        t.classList.toggle('is-active', active);
        t.setAttribute('aria-selected', active ? 'true' : 'false');
      });
      distroPanels.forEach((panel) => {
        panel.hidden = panel.dataset.distroPanel !== target;
      });
    });
  });

  // --- Barra de secciones: la activa muestra icono + nombre ---
  const navLinks = [...document.querySelectorAll('.nav-link[data-nav]')];
  const navSections = navLinks.map((l) => document.getElementById(l.dataset.nav));

  function updateNav() {
    const line = window.innerHeight * 0.35;
    let current = null;
    navSections.forEach((s) => {
      if (s && s.getBoundingClientRect().top <= line) current = s.id;
    });
    if (window.innerHeight + window.scrollY >= document.documentElement.scrollHeight - 4) {
      current = navLinks[navLinks.length - 1].dataset.nav;
    }
    navLinks.forEach((l) => {
      const active = l.dataset.nav === current;
      l.classList.toggle('is-active', active);
      if (active) l.setAttribute('aria-current', 'page');
      else l.removeAttribute('aria-current');
    });
  }

  // Cada píldora lleva a su sección con scroll suave y se activa al instante
  const reduce = window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  navLinks.forEach((l) => {
    l.addEventListener('click', (e) => {
      const target = document.getElementById(l.dataset.nav);
      if (!target) return;
      e.preventDefault();
      target.scrollIntoView({ behavior: reduce ? 'auto' : 'smooth', block: l.dataset.nav === 'inicio' ? 'start' : 'start' });
      history.replaceState(null, '', '#' + l.dataset.nav);
      navLinks.forEach((o) => {
        const on = o === l;
        o.classList.toggle('is-active', on);
        if (on) o.setAttribute('aria-current', 'page'); else o.removeAttribute('aria-current');
      });
    });
  });

  window.addEventListener('scroll', updateNav, { passive: true });
  window.addEventListener('resize', updateNav);
  updateNav();

  // --- Copy to Clipboard ---
  document.querySelectorAll('[data-copy]').forEach((btn) => {
    btn.addEventListener('click', async () => {
      const text = btn.dataset.copy;
      try {
        await navigator.clipboard.writeText(text);
        showSnackbar(`Copiado: ${text}`);
      } catch {
        showSnackbar('No se pudo acceder al portapapeles');
      }
    });
  });
})();