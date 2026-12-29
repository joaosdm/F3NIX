// F3NIX — Flagship Hero Rail Switcher + PT-BR / EN i18n

const HERO_SLIDES = {
  video: {
    mode: 'video',
    img: 'assets/preview_f3nix_orbita.png',
    kicker_pt: 'A ALTERNATIVA MODERNA AO AURORA • XBOX 360',
    kicker_en: 'THE MODERN ALTERNATIVE TO AURORA • XBOX 360',
    title_a_pt: 'O Novo Sistema',
    title_b_pt: 'do seu Xbox 360.',
    title_a_en: 'The New System',
    title_b_en: 'for your Xbox 360.',
    lead_pt:
      'Muito mais que um menu: o F3NIX é uma alternativa completa ao Aurora para Xbox 360 desbloqueado — unindo dashboard moderna, jogos na nuvem, loja de emuladores e acesso a títulos de nova geração (GeForce NOW, Steam, Epic e xCloud).',
    lead_en:
      'Far more than a launcher: F3NIX is a complete modern alternative to Aurora for unlocked Xbox 360 consoles — uniting a next-gen dashboard, cloud games, 1-click emulator store, and modern titles (GeForce NOW, Steam, Epic & xCloud).'
  },
  dashboard: {
    mode: 'image',
    img: 'assets/preview_fenix_layout.png',
    kicker_pt: 'INTERFACE LIQUID GLASS 3D',
    kicker_en: 'LIQUID GLASS 3D INTERFACE',
    title_a_pt: 'Um menu moderno',
    title_b_pt: 'digno de nova geração.',
    title_a_en: 'A modern dashboard',
    title_b_en: 'worthy of next-gen.',
    lead_pt:
      'Capas em tela cheia, navegação super fluida a 60 FPS e botões A/B/X/Y fáceis de entender — sem códigos técnicos nem telas confusas.',
    lead_en:
      'Full-screen key art, buttery 60 FPS navigation, and classic A/B/X/Y prompts — with zero technical clutter.'
  },
  stream: {
    mode: 'image',
    img: 'assets/preview_f3nix_stream_play.png',
    kicker_pt: 'F3NIX STREAM PLAY • 60 FPS',
    kicker_en: 'F3NIX STREAM PLAY • 60 FPS',
    title_a_pt: 'GeForce NOW & Steam',
    title_b_pt: 'direto na tela da sala.',
    title_a_en: 'GeForce NOW & Steam',
    title_b_en: 'straight to your TV.',
    lead_pt:
      'Transmita jogos pesados de PC e nuvem para o Xbox 360 com baixa latência e controle nativo, sem precisar trocar de console.',
    lead_en:
      'Stream demanding PC and cloud games to your Xbox 360 with ultra-low latency and native controller support.'
  },
  cloud: {
    mode: 'image',
    img: 'assets/preview_f3nix_cloud.png',
    kicker_pt: 'F3NIX CLOUD • GOOGLE DRIVE',
    kicker_en: 'F3NIX CLOUD • GOOGLE DRIVE',
    title_a_pt: 'Sua biblioteca inteira',
    title_b_pt: 'sempre na nuvem.',
    title_a_en: 'Your entire library',
    title_b_en: 'always in the cloud.',
    lead_pt:
      'Navegue nas suas pastas da nuvem, baixe jogos e ROMs direto para o HD do Xbox 360 e mantenha seus saves protegidos.',
    lead_en:
      'Browse your cloud folders, download games and ROMs straight to your Xbox 360 hard drive, and keep your saves safe.'
  },
  store: {
    mode: 'image',
    img: 'assets/preview_f3nix_store.png',
    kicker_pt: 'HOMEBREW STORE • 1-CLIQUE',
    kicker_en: 'HOMEBREW STORE • 1-CLICK',
    title_a_pt: 'Clássicos e emuladores',
    title_b_pt: 'em apenas 1 clique.',
    title_a_en: 'Classics & emulators',
    title_b_en: 'in just 1 click.',
    lead_pt:
      'Instale RetroArch, PS1, Super Nintendo, N64, Arcade e utilitários direto pelo controle, com atualizações automáticas.',
    lead_en:
      'Install RetroArch, PS1, SNES, N64, Arcade, and utilities straight from your controller, with automatic updates.'
  }
};

const I18N = {
  pt: {
    nav_nextgen: 'Nova Geração',
    nav_exp: 'Experiência',
    nav_start: 'Como Começar',
    nav_faq: 'Dúvidas',
    cta_start: 'Começar Agora',
    cta_explore: 'Explorar Jogos & Recursos',
    rail_1: 'Nova Geração',
    rail_2: 'Menu Moderno',
    rail_3: 'GeForce & Steam',
    rail_4: 'Jogos na Nuvem',
    rail_5: 'Loja 1-Clique',
    ng_eyebrow: 'Veja o que seu 360 pode fazer',
    ng_title: 'Jogos atuais, biblioteca de PC e nuvem em um só lugar.',
    ng_sub: 'Esqueça menus antigos e complicados. Escolha o jogo, aperte A e divirta-se na tela grande.',
    m1_t: 'Epic Games, Game Pass & Orbita (xCloud)',
    m1_d: "Jogue Forza Horizon, Call of Duty, EA FC, Assassin's Creed e Fortnite direto no seu Xbox 360 com integração em 1 clique.",
    m2_t: 'NVIDIA GeForce NOW',
    m2_d: 'Gráficos de PC gamer no máximo rodando liso na sua TV usando o controle do Xbox 360.',
    m3_t: 'Sua Biblioteca da Steam',
    m3_d: 'Traga seus jogos da Steam para o sofá sem precisar comprar outro console.',
    m4_t: 'F3NIX Cloud & Saves',
    m4_d: 'Baixe jogos e ROMs direto da sua nuvem para o HD do 360 e mantenha seus saves protegidos.',
    m5_t: 'Loja de Emuladores, Mods & Traduções',
    m5_d: 'Instale emuladores, traduções PT-BR e mods diretamente nos seus jogos pelo controle, com backup automático dos arquivos originais.',
    sp_eyebrow: 'Alternativa Completa ao Aurora',
    sp_title: 'Um sistema completo de desbloqueio. Não apenas um launcher.',
    sp_sub: 'O F3NIX substitui o Aurora como a dashboard principal do seu Xbox 360 — gerenciando seus jogos, saves, emuladores, rede, temperatura e atualizações em um só lugar, com visual de nova geração.',
    sp1_t: 'Capas em Tela Cheia, Zero Poluição',
    sp1_d: 'Seus jogos aparecem organizados com arte bonita, sem códigos estranhos nem pastas confusas.',
    sp2_t: 'Apague Jogos e Atualize pelo Controle',
    sp2_d: 'Libere espaço no HD direto pelo menu e receba novidades do F3NIX automaticamente.',
    sp3_t: 'Console Sempre Frio e Protegido',
    sp3_d: 'Veja a temperatura na tela, ajuste o cooler e mantenha o Xbox 360 seguro em rede local.',
    st_eyebrow: 'Comece em Minutos',
    st_title: '3 passos simples para transformar seu Xbox 360',
    st_sub: 'Compatível com ABadAvatar + XeUnshackle, RGH e JTAG. Gratuito e 100% open-source.',
    st1_t: 'Baixe o F3NIX',
    st1_d: 'Pegue a versão mais recente gratuitamente no nosso GitHub oficial, com instalador para Windows e Linux.',
    st2_t: 'Coloque no Pendrive ou Rede',
    st2_d: 'Use o instalador Plug & Play no USB ou envie direto para o seu Xbox 360 pelo Wi-Fi / cabo de rede.',
    st3_t: 'Ligue e Jogue',
    st3_d: 'Abra o F3NIX no console: seus jogos, emuladores, nuvem e streaming já ficam prontos na tela inicial.',
    dev_summary: 'Ver comandos de instalação avançada (USB / FTP / launch.ini) ▾',
    faq_title: 'Dúvidas Frequentes',
    q1_t: 'Quais Xbox 360 são compatíveis?',
    q1_a: 'Funciona em consoles com ABadAvatar + XeUnshackle, RGH e JTAG, rodando em 720p a 60 FPS.',
    q2_t: 'Dá mesmo para jogar games novos no 360?',
    q2_a: 'Sim! Com o Stream Play (GeForce NOW, Steam, Epic) e a integração em 1 clique com o Orbita (xCloud), você joga títulos atuais a 60 FPS na sua TV.',
    q3_t: 'Preciso de PC ligado o tempo todo?',
    q3_a: 'Não! Jogos do 360, emuladores, loja 1-clique e menu funcionam 100% direto no console. Só o streaming de PC usa seu computador na rede.',
    q4_t: 'É seguro e gratuito?',
    q4_a: 'Sim, 100% gratuito e open-source (licença MIT). Recomendamos sempre uso offline/LAN local e manter o liveblock ativado no launch.ini.',
    footer_note: 'F3NIX é um projeto comunitário open-source (MIT) sem afiliação com Microsoft, Xbox, Sony, NVIDIA, Valve ou Orbita. Marcas citadas pertencem aos seus respectivos proprietários. Use sempre em rede local/offline e respeite as diretrizes de segurança do console.'
  },
  en: {
    nav_nextgen: 'Next-Gen',
    nav_exp: 'Experience',
    nav_start: 'Get Started',
    nav_faq: 'FAQ',
    cta_start: 'Get Started',
    cta_explore: 'Explore Games & Features',
    rail_1: 'Next-Gen',
    rail_2: 'Modern Menu',
    rail_3: 'GeForce & Steam',
    rail_4: 'Cloud Games',
    rail_5: '1-Click Store',
    ng_eyebrow: 'See What Your 360 Can Do',
    ng_title: 'Modern hits, PC library, and cloud gaming in one place.',
    ng_sub: 'Forget outdated, clunky menus. Pick a game, press A, and play on the big screen.',
    m1_t: 'Epic Games, Game Pass & Orbita (xCloud)',
    m1_d: "Play Forza Horizon, Call of Duty, EA FC, Assassin's Creed, and Fortnite right on your Xbox 360 with 1-click integration.",
    m2_t: 'NVIDIA GeForce NOW',
    m2_d: 'Maxed-out PC graphics running smoothly on your TV with your Xbox 360 controller.',
    m3_t: 'Your Steam Library',
    m3_d: 'Bring your Steam games to the couch without buying a brand-new console.',
    m4_t: 'F3NIX Cloud & Saves',
    m4_d: 'Download games and ROMs straight from your cloud to the 360 hard drive and back up your saves.',
    m5_t: 'Emulators, Mods & Translations Store',
    m5_d: 'Install emulators, community translations, and mods straight into your games from the controller, with automatic original-file backups.',
    sp_eyebrow: 'Complete Alternative to Aurora',
    sp_title: 'A full unlock dashboard. Not just a launcher.',
    sp_sub: 'F3NIX replaces Aurora as your Xbox 360 main dashboard — managing games, saves, emulators, network, thermals, and updates in one next-gen system.',
    sp1_t: 'Full-Screen Art, Zero Clutter',
    sp1_d: 'Your games appear organized with gorgeous covers — no cryptic IDs or messy folders.',
    sp2_t: 'Uninstall & Update with Your Controller',
    sp2_d: 'Free up drive space right from the menu and receive F3NIX updates automatically.',
    sp3_t: 'Always Cool & Protected',
    sp3_d: 'See live temperatures on screen, tune fan speed, and keep your Xbox 360 safe on your local network.',
    st_eyebrow: 'Start in Minutes',
    st_title: '3 simple steps to transform your Xbox 360',
    st_sub: 'Compatible with ABadAvatar + XeUnshackle, RGH, and JTAG. Free and 100% open-source.',
    st1_t: 'Download F3NIX',
    st1_d: 'Grab the latest release free on our official GitHub, including Windows & Linux installers.',
    st2_t: 'Copy to USB or Send Over Network',
    st2_d: 'Use the Plug & Play USB installer or send straight to your Xbox 360 over Wi-Fi or Ethernet.',
    st3_t: 'Power On & Play',
    st3_d: 'Launch F3NIX on your console: your games, emulators, cloud, and streaming are ready on screen.',
    dev_summary: 'View advanced install commands (USB / FTP / launch.ini) ▾',
    faq_title: 'Frequently Asked Questions',
    q1_t: 'Which Xbox 360 consoles are supported?',
    q1_a: 'Works on consoles with ABadAvatar + XeUnshackle, RGH, and JTAG, running natively at 720p 60 FPS.',
    q2_t: 'Can it really play next-gen games on Xbox 360?',
    q2_a: 'Yes! With Stream Play (GeForce NOW, Steam, Epic) and 1-click Orbita (xCloud) integration, you can play modern titles at 60 FPS on your TV.',
    q3_t: 'Do I need a PC running all the time?',
    q3_a: 'No! Xbox 360 games, emulators, 1-click store, and the dashboard run 100% on the console. Only PC streaming uses your computer.',
    q4_t: 'Is it safe and free?',
    q4_a: 'Yes, 100% free and open-source (MIT License). Always prefer offline/local LAN usage and keep liveblock enabled in launch.ini.',
    footer_note: 'F3NIX is a community open-source project (MIT) not affiliated with Microsoft, Xbox, Sony, NVIDIA, Valve, or Orbita. All trademarks belong to their respective owners. Always use on local/offline networks.'
  }
};

let currentLang = 'pt';
let currentSlide = 'video';

function renderSlide(key) {
  currentSlide = key;
  const s = HERO_SLIDES[key];
  if (!s) return;

  const hero = document.getElementById('hero');
  const img = document.getElementById('hero-media-img');
  const kicker = document.getElementById('hero-kicker');
  const title = document.getElementById('hero-title');
  const lead = document.getElementById('hero-lead');

  if (hero) hero.classList.toggle('mode-image', s.mode === 'image');
  if (img) img.src = s.img;
  if (kicker) kicker.textContent = s[`kicker_${currentLang}`];
  if (title) {
    title.innerHTML = `<span>${s[`title_a_${currentLang}`]}</span><br /><span class="text-accent">${s[`title_b_${currentLang}`]}</span>`;
  }
  if (lead) lead.textContent = s[`lead_${currentLang}`];

  document.querySelectorAll('.rail-card').forEach((btn) => {
    btn.classList.toggle('active', btn.dataset.slide === key);
  });
}

function applyLanguage(lang) {
  currentLang = lang;
  document.documentElement.lang = lang === 'pt' ? 'pt-BR' : 'en';

  document.querySelectorAll('[data-i18n]').forEach((el) => {
    const key = el.getAttribute('data-i18n');
    if (I18N[lang][key]) el.textContent = I18N[lang][key];
  });

  document.querySelectorAll('.lang-btn').forEach((btn) => {
    btn.classList.toggle('active', btn.dataset.lang === lang);
  });

  renderSlide(currentSlide);
}

document.addEventListener('DOMContentLoaded', () => {
  document.querySelectorAll('.lang-btn').forEach((btn) => {
    btn.addEventListener('click', () => applyLanguage(btn.dataset.lang));
  });

  document.querySelectorAll('.rail-card').forEach((btn) => {
    btn.addEventListener('click', () => renderSlide(btn.dataset.slide));
  });

  applyLanguage('pt');
});
