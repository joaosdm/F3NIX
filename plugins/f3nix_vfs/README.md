# F3NIX Universal Translation VFS Plugin (`f3nix_vfs.xex`)

Plugin DashLaunch leve para Xbox 360 (RGH/JTAG) que permite traduzir jogos **independente do formato (GOD, XEX, XBLA ou Disco)** sem nunca modificar os arquivos originais do jogo.

## Como funciona
- Quando um jogo abre um arquivo de legenda/texto, o plugin verifica se existe o arquivo traduzido em:
  `Hdd1:\F3NIX\Translations\<TitleID>\<caminho_relativo>`
- Se existir, o kernel redireciona a leitura em tempo real para o arquivo em Português (BR).
- Se não existir, o jogo lê o arquivo original normalmente.

## Instalação no `launch.ini`
```ini
[Plugins]
plugin2 = Hdd1:\F3NIX\f3nix_vfs.xex
```

## Compatibilidade com a F3NIX Store
A F3NIX Store instala todas as traduções automaticamente em `Hdd1:\F3NIX\Translations\<TitleID>\` e grava o marcador `.f3nix_ptbr_installed`. Para jogos XEX extraídos, a Store também espelha os arquivos na pasta do jogo com backup automático em `.f3nix_backup\`.
