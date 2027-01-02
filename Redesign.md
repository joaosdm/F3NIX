# F3NIX Dashboard (Xbox 360) — Especificação Completa de Redesign UI/UX

> **Objetivo para o Agente de Desenvolvimento:** Refatorar a interface gráfica (UI) do launcher **F3NIX** para atingir acabamento moderno de console de nova geração (**inspiração principal: PS5** na Home/Emuladores, **Netflix** na F3NIX Store e **Smart TV moderna** no F3NIX TV), mantendo total fidelidade à identidade visual da logo oficial (`f3nix_logo.jpg` e `f3nix_wordmark.png`) e respeitando as limitações de performance do hardware do Xbox 360 (resolução base `1280x720`, evitando *blur* em tempo real pesado na GPU).

---

## 1. Identidade Visual & Design System (Baseado na Logo F3NIX)

A paleta abaixo foi extraída diretamente da logo da Fênix (corpo em laranja-fogo vibrante, pontas das asas em azul-gelo/ciano metálico e tipografia em prata/branco sobre fundo preto absoluto).

### 1.1 Paleta de Cores (Tokens)

| Token | Hex / RGBA | Uso Principal |
| :--- | :--- | :--- |
| `--bg-base` | `#080A0F` | Fundo base de telas sem wallpaper (Configurações, Cloud, Store) |
| `--bg-surface` | `rgba(15, 20, 30, 0.78)` | Cards, painéis e botões secundários (*Glassmorphism* leve sem blur pesado) |
| `--bg-surface-hover` | `rgba(26, 34, 50, 0.88)` | Superfície em estado de foco ou item selecionado em listas |
| `--border-subtle` | `rgba(200, 214, 229, 0.14)` | Borda padrão de `1px` em cards e pílulas (brilho prata metálico) |
| `--accent-phoenix` | `#FF6A1A` | Cor primária de ação (CTA principal `Jogar`, `Instalar`, `Assistir Agora`) |
| `--accent-phoenix-grad` | `linear-gradient(135deg, #FF5514, #FF9436)` | Gradiente de destaque para botões primários e barras de progresso |
| `--accent-ice` | `#4CC9F0` | Cor secundária (pontas das asas): tags técnicas, foco secundário, badges `HD`/`60 FPS`, toggles ativos |
| `--text-primary` | `#F4F7FA` | Títulos, nomes de jogos/canais e textos principais (branco prata) |
| `--text-secondary` | `#94A3B8` | Subtítulos, metadados, sinopses e abas inativas |
| `--status-live` | `#EF4444` | Indicador `AO VIVO` no F3NIX TV |
| `--status-ok` | `#22C55E` | Indicador online, item `Instalado` e saúde térmica normal |

### 1.2 Tipografia & Correção de Fontes (CRÍTICO)

* **Problema atual:** Fonte muito fina (causa serrilhado em 720p), falta de acentuação (`Opcoes`, `Secoes`, `Gratis`, `Saude`, `Configuracoes`) e artefatos de renderização horizontal.
* **Solução obrigatória:**
  1. Substituir a fonte atual por uma *sans-serif* geométrica limpa (**Inter**, **Outfit** ou **Plus Jakarta Sans**).
  2. Pré-renderizar o atlas de fonte com **suporte completo a UTF-8 / Latin-1** (`á, é, í, ó, ú, â, ê, ô, ã, õ, ç, Á, É, Í, Ó, Ú, Ã, Õ, Ç`).
  3. Carregar **3 pesos reais**: `Regular (400)`, `Medium (500)` e `Bold (700)`.
  4. **Escala tipográfica (base 1280x720):**
     * Título Hero (Nome do jogo/filme): `44px–52px` (`Bold 700`)
     * Título de Tela / Seção: `26px–30px` (`Bold 700`)
     * Corpo / Botões / Itens de Lista: `20px–22px` (`Medium 500`)
     * Metadados / Badges / Rodapé: `16px–18px` (`Regular 400` ou `Medium 500`) — *nunca usar menor que 16px para leitura em TV*.

### 1.3 Regras Globais de Layout e Componentes

1. **Fim do Texto Vazando (Dynamic Auto-Width):**
   * **Nunca** usar largura fixa em botões, pílulas de categoria ou badges.
   * Fórmula obrigatória: `width = measureTextWidth(label) + iconWidth + iconGap + (paddingX * 2)`.
   * Padrão de *padding*: Botões (`paddingX: 24px`, `height: 46px`, `radius: 23px`); Badges/Pílulas (`paddingX: 14px`, `height: 28px`, `radius: 14px`).
2. **Sistema de Foco (Focus Ring estilo PS5):**
   * Todo elemento focado pelo controle deve receber:
     * Escala suave: `1.06x` (cards) ou `1.03x` (botões).
     * Borda luminosa dupla ou externa: `2px` sólido em `#F4F7FA` ou `#FF6A1A` com `3px` de espaçamento (*offset*) do card.
     * Brilho sutil (*outer glow* pré-renderizado via textura 9-slice, leve para a GPU do 360).
3. **Vinhetas de Contraste (Scrims):**
   * Em qualquer tela com wallpaper/fanart de fundo, aplicar dois degradês escuros sobre a arte e abaixo da UI:
     * **Topo:** `rgba(8, 10, 15, 0.85)` até `transparent` nos primeiros `18%` da altura (protege logo, abas e perfil).
     * **Esquerda/Base:** `rgba(8, 10, 15, 0.90)` até `transparent` nos primeiros `50%` da largura (protege título, sinopse e botões).
4. **Rodapé Unificado (Controller Prompts):**
   * Eliminar completamente a mistura entre `[A]`, `[X]`, `[LB/RB]` em texto e ícones coloridos.
   * Criar um componente único `FooterBar` usado em **100% das telas**, exibindo sprites limpos e padronizados para `A`, `B`, `X`, `Y`, `LB`, `RB`, `LT`, `RT` e D-Pad, com espaçamento mínimo de `28px` entre cada ação.

---

## 2. Especificação Tela por Tela

### 2.1 Home (`01_home.jpg`) — Arquitetura PS5

**Objetivo:** Liberar o centro e o lado direito para a arte do jogo brilhar, movendo a navegação de jogos para o topo (assinatura do PS5) e removendo o excesso de caixas na parte inferior.

* **Barra Superior (`y: 0` até `68px`):**
  * **Esquerda:** Wordmark oficial `f3nix_wordmark.png` (altura `26px`) + Abas principais: `Jogos` | `Emuladores` | `Mídia`. Aba ativa em `#F4F7FA` (`Bold 700`), inativas em `rgba(244, 247, 250, 0.5)`.
  * **Direita:** Ícones monocromáticos limpos (`22px`): Busca, Arquivos, Ajustes, seguido de Avatar circular + `ClunkyOwl7` (sem pílula verde pesada do Gamerscore; se exibir Gamerscore, mostrar discretamente em cinza/prata) e Relógio (`20:03`).
* **Fileira de Jogos no Topo (`y: 82px`):**
  * Carrossel horizontal logo abaixo da barra superior.
  * Primeiro item fixo: Ícone da **F3NIX Store** (com o emblema da Fênix laranja).
  * Itens seguintes: Jogos recentes em cards quadrados arredondados (`border-radius: 14px`).
  * Tamanho inativo: `88x88px`; tamanho em foco: `112x112px` com Focus Ring luminoso.
  * Último item da fila: Card `Biblioteca` para abrir a grade completa de jogos.
* **Área Hero do Jogo (`y: 260px` a `540px`, lado esquerdo):**
  * Tag superior em `--accent-ice`: `CONTINUAR JOGANDO` (ou `NOVO JOGO`).
  * Título do jogo em `48px Bold` (com suporte futuro a exibir o logo PNG transparente do jogo, se existir).
  * Metadado em português correto: `Ainda não jogado` ou `Jogado há 2 horas`.
  * **Botões de Ação:**
    * `[A] Jogar`: Botão primário largo com gradiente `--accent-phoenix-grad` e texto branco `Bold`.
    * `[X] Opções`: Botão secundário circular ou pílula em `--bg-surface` com borda `--border-subtle`.
* **Faixa Inferior (`y: 575px`):**
  * Remover a fileira antiga de 6 caixas (`Store`, `TV`, `Órbita`, `Cloud`, `Arquivos`, `Ajustes`), pois `Store` foi para o início do carrossel, `TV` está na aba `Mídia`, e `Arquivos`/`Ajustes` estão no topo direito.
  * Opcionalmente, exibir 3 a 4 cartões compactos de **Acesso Rápido** (*F3NIX TV*, *F3NIX Cloud*, *Órbita*) ou manter limpo apenas com o `FooterBar` unificado.

---

### 2.2 Emuladores (`02_emulators.jpg`) — Catálogo Retrô Organizado

* **Correção de Duplicidade:** Remover a repetição de `PlayStation 1 - PCSXR-360` abaixo do título. Manter `PLAYSTATION 1 · PCSXR-360` apenas na tag superior em `--accent-ice` e usar o subtítulo abaixo do nome do jogo para metadados úteis (ex.: `ISO / BIN · 412 MB` ou `Última sessão: 15 min`).
* **Seletor de Consoles (Substituindo `[Y] Trocar Emulador` flutuante):**
  * Remover o texto `[Y] Trocar Emulador` que flutua sobre o controle do PS1.
  * Adicionar uma barra horizontal de pílulas de plataformas logo acima dos jogos: `PS1` | `SNES` | `GBA` | `Mega Drive` | `Arcade`, com prompts `[LT]` e `[RT]` nas extremidades. Plataforma ativa em `--accent-phoenix`.
* **Cards de ROMs sem Capa (Fallback Inteligente):**
  * Substituir a repetição da foto genérica do console PS1 por um card estilizado: fundo gradiente escuro na cor da plataforma + ícone pequeno do console no canto superior esquerdo + **título da ROM centralizado/alinhado à base em `18px Bold`** (com quebra de até 2 linhas) para identificação imediata sem precisar focar um por um.
* **Hierarquia de Botões:** Aplicar o gradiente laranja `--accent-phoenix-grad` no botão `[A] Jogar` para manter consistência com a Home.

---

### 2.3 F3NIX Store (`03_store.png`) — Redesign Estilo Netflix

**Objetivo:** Eliminar o aspecto vazio de caixas com gradientes abstratos, criando uma vitrine rica com navegação vertical por trilhos horizontais.

* **Sidebar Retrátil à Esquerda (`width: 64px` recolhida / `220px` expandida):**
  * Ícones limpos para: `Busca`, `Início`, `Jogos 360`, `Mods & 60 FPS`, `Emuladores`, `Temas`, `Downloads`.
  * Ao pressionar `Esquerda` no primeiro item de um trilho, a sidebar expande com fundo `rgba(8, 10, 15, 0.94)`.
* **Hero Banner Cinematográfico (Metade Superior — `height: 360px`):**
  * Fundo direito preenchido por screenshot/arte em alta resolução do item selecionado com *scrim* escuro à esquerda e na base.
  * Conteúdo à esquerda:
    * Badge superior em `--accent-ice`: `JOGO INDIE 360` ou `PATCH 60 FPS`.
    * Título em `42px Bold`.
    * Linha de metadados: `Grátis  •  171.2 MB  •  MIT  •  v1.0`.
    * Descrição curta (máximo 2 linhas, `18px`, `--text-secondary`).
    * Botões de ação:
      * **`[A] Instalar`** (CTA primário em `--accent-phoenix-grad` — ou `Jogar` se já instalado).
      * **`[X] Detalhes`** (secundário em `--bg-surface`).
      * **`[Y] Favoritar`** (botão ícone estrela em `--bg-surface`).
* **Trilhos Horizontais (Rows — Metade Inferior):**
  * Empilhar seções roláveis verticalmente:
    1. *Em Alta no F3NIX*
    2. *Jogos Xbox 360 Gratuitos & Homebrews*
    3. *Patches 60 FPS & Mods para Seus Jogos*
    4. *Emuladores & Pacotes Prontos*
  * **Design dos Cards (`16:9`, `240x135px`, `radius: 10px`):**
    * Usar **arte/capa real** do jogo ou mod (para patches/mods, usar a capa do jogo original com overlay escuro suave).
    * Canto superior esquerdo: Badge compacto (`60 FPS`, `MOD`, `INDIE`, `GRÁTIS`).
    * Canto superior direito: Tamanho (`171.2 MB`) em pílula escura semitransparente.
    * Base do card: Título em `18px Bold` sobre degradê escuro + barra de progresso laranja de `3px` na borda inferior durante downloads (ou badge verde `Instalado`).
  * Remover os pontinhos soltos na extremidade direita; exibir contador `1 / 12` alinhado à direita do título de cada trilho.

---

### 2.4 F3NIX TV (`04_fenix_tv.png`) e Player (`05_tv_player.png`) — Visual Smart TV

**Objetivo:** Transformar a lista técnica atual em um guia de TV moderno com identidade visual (logos dos canais), mais controles de usuário e HUD interativo no player.

* **Cabeçalho e Filtros de Categoria:**
  * Topo esquerdo: Logo `F3NIX` + `TV` + badge `AO VIVO` em `--status-live` (com *padding* dinâmico, sem vazar).
  * Topo direito: Contador `43 canais` em pílula limpa + botão `[LT] Buscar`.
  * Barra de categorias (`LB`/`RB`): `★ Favoritos` | `Todos` | `Filmes` | `Esportes` | `Animes` | `Séries` | `Infantil` | `Notícias`. Pílulas com largura dinâmica e `10px` de espaçamento.
* **Coluna Esquerda — Lista de Canais com Logos (`width: 44%`):**
  * Cada item (`height: 68px`, `radius: 10px`) deve conter:
    * **Logo oficial do canal** (`44x44px`, `radius: 8px`) em container padronizado (com *fallback* das iniciais do canal se o logo não carregar).
    * **Nome do canal** em `20px Bold` (`#F4F7FA`).
    * **Subtítulo limpo:** Nome do programa atual (via EPG) ou gênero discreto (`Filmes · PT-BR`). **Remover** a repetição de `Filmes Gratis AO VIVO` em todas as linhas.
    * **Indicadores à direita:** Bolinha vermelha (`8px`) indicando sinal ativo + ícone de estrela dourada se o canal for favorito.
* **Coluna Direita — Painel de Destaque & Novos Botões (`width: 52%`):**
  * **Card de Preview Superior:** Fundo escuro com degradê sutil na cor do canal/Fênix, exibindo o **logo grande do canal** (`72px`), título em `30px Bold`, badges organizadas sem overflow (`AO VIVO`, `720p HD`, `PT-BR`, `Pluto TV`) e sinopse do canal/programa.
  * **Remover** a caixa verde de instrução (`Selecione um canal e pressione A para assistir.`), que ocupa espaço desnecessário.
  * **Grade de Botões de Ação (Expandida):**
    * **`[A] Assistir Agora`** — CTA primário em `--accent-phoenix-grad`.
    * **`[X] Favoritar`** — Alterna favorito (`Favoritar` / `Nos Favoritos`).
    * **`[Y] Guia (EPG)`** — Exibe programação do canal / próximos programas.
    * **`[RB] Atualizar`** — Recarrega lista de canais / proxy.
    * **`[RT] Trocar Proxy / Qualidade`** — Alterna servidor ou resolução quando disponível.
* **Player de Vídeo (`05_tv_player.png`) — OSD / HUD Moderno:**
  * Implementar barra inferior translúcida (`rgba(8, 10, 15, 0.85)`) que aparece ao pressionar qualquer tecla e some automaticamente após `4s`:
    * Esquerda: Logo do canal + Nome + Programa atual + badge `AO VIVO`.
    * Direita: Prompts rápidos: `[↑/↓] Trocar Canal`, `[←] Mini-Guia`, `[X] Favoritar`, `[Y] Info Stream (Resolução/Bitrate/Buffer)`, `[B] Voltar`.
  * **Mini-Guia Lateral (`[←]`):** Gaveta translúcida sobre o vídeo à esquerda permitindo fazer *zapping* visual vendo os logos dos canais sem sair da transmissão.

---

### 2.5 F3NIX Cloud (`06_cloud.png`) e Configurações (`07_settings.png`)

* **F3NIX Cloud:**
  * Corrigir imediatamente o *overflow* do badge `NUVEM PESSOAL`, dos botões `Conectar Minha Nuvem` e `Configurar Manualmente`, e do rodapé onde o texto encosta no botão `[B]`.
  * Envolver o QR Code em um card branco com `padding: 14px`, `border-radius: 16px` e borda externa sutil em `--accent-ice` para integrar melhor ao fundo escuro.
  * Adicionar badge de status no topo do card esquerdo (`Desconectado` em cinza ou `Conectado · PC/NAS` em `--status-ok`).
* **Configurações:**
  * Corrigir acentuação (`Configurações`, `Saúde do Console`, `Segurança e Sobre`, `Português (BR)`, `Modo Avançado`) e eliminar os artefatos de linha nos textos com a nova fonte.
  * Adicionar ícones monocromáticos (`20px`) à esquerda de cada item da barra lateral.
  * Estilizar os toggles ativos com `--accent-phoenix` ou `--accent-ice` e padronizar o rodapé com ícones gráficos (sem misturar `[LB / RB]` em texto).

---

## 3. Checklist de Execução para o Agente

* \[x\] **Passo 1 (Core UI):** Substituir fonte (atlas UTF-8/Latin-1 em 3 pesos — Inter Regular/Medium/Bold), criar função de largura dinâmica para botões/pílulas e padronizar `FooterBar` com sprites de controle.
* \[x\] **Passo 2 (Tokens & Componentes):** Aplicar paleta oficial da logo F3NIX (`#080A0F`, `#FF6A1A`, `#4CC9F0`, `#F4F7FA`), criar `FocusRing`, `GlassCard` e `ScrimOverlay`.
* \[x\] **Passo 3 (Home & Emuladores):** Migrar carrossel de jogos para o topo (layout PS5), aplicar CTA laranja no botão `Jogar`, remover texto duplicado em Emuladores e criar cards com título para ROMs sem capa + capas oficiais Libretro.
* \[x\] **Passo 4 (F3NIX Store):** Implementar layout Netflix (Sidebar retrátil + Hero Banner + trilhos horizontais com cards `16:9` usando artes reais e badges).
* \[x\] **Passo 5 (F3NIX TV & Player + Áudio 48 kHz):** Adicionar logos próprios para todos os 43 canais na lista e no preview, limpar textos repetidos, adicionar HUD/OSD moderno no player e implementar áudio estéreo 48 kHz ao vivo via `xboxkrnl.exe` (`XAudioRegisterRenderDriverClient` / `XAudioSubmitRenderDriverFrame`) com alinhamento de 4 bytes.
* \[x\] **Passo 6 (Cloud & Ajustes):** Corrigir todos os *overflows* de texto, adicionar ícones na barra lateral de Ajustes e validar acentuação em 100% das strings do projeto.