# WinePro-Office365

**Wine 1.0 (1.0-build-027)**

Uma distribuição pronta para uso do **Wine 12.0-rc2**, com um gerenciador de
garrafas (*bottles*) no estilo do CrossOver: cada aplicativo do Windows pode
morar no seu próprio ambiente isolado, com configurações próprias, atalhos no
menu, backup e diagnóstico do sistema.

> **Expectativas realistas:** nenhuma versão do Wine (nem o CrossOver) roda
> *todos* os programas do Windows sem erros. Programas com anti-cheat em
> modo kernel, drivers de dispositivo, DRM agressivo ou dependências muito
> novas do Windows podem não funcionar. Consulte o
> [AppDB do WineHQ](https://appdb.winehq.org/) antes de instalar um programa
> importante e use o `winebottle doctor` para verificar o seu sistema.

## O que vem nesta versão

| Recurso | Detalhes |
|---|---|
| Motor Wine 12.0-rc2 | Compilação **WoW64**: roda programas de 64 e 32 bits no mesmo prefixo |
| Instalação isolada | Instalado em `/opt/wine-1.0`; não substitui o `wine` da distribuição |
| Garrafas | Um prefixo isolado por aplicativo, em `~/.local/share/winebottles` |
| Predefinições | `default`, `gaming`, `office` e `legacy` aplicam as configurações certas de uma vez |
| Atalhos | Adiciona programas do Windows ao menu de aplicativos do desktop |
| Abrir com duplo clique | Arquivos `.exe`, `.msi` e `.lnk` abrem na garrafa padrão |
| Microsoft 365 / Office | Instala, entra com a sua conta e abre Word, Excel e PowerPoint; exige licença própria |
| Backup e restauração | Uma garrafa inteira vira um `.tar.gz` portátil |
| Aplicativo **Wine 1.0 Garrafas** | Interface nativa GTK 4 / libadwaita, adaptável a telas estreitas, tema preto elegante com acento dourado |
| Grade de programas | Os programas instalados aparecem com o ícone real, prontos para abrir com um clique |
| Diagnóstico | Verificação do sistema: Vulkan, OpenGL, áudio, GStreamer, ntsync e mais |
| Mídia e gráficos | Vulkan, OpenGL, Wayland, GStreamer, FFmpeg, VA-API, OpenCL, PulseAudio, SDL2 (controles), USB, CUPS (impressão), SANE (scanners) |

## Telas

### Garrafa e programas instalados

<img width="826" height="1312" alt="Janela da garrafa office, com os programas instalados e as opções de compatibilidade" src="https://github.com/user-attachments/assets/af2e873a-8af5-4f11-a928-0f7e61fa56f6" />

<img width="826" height="852" alt="Ferramentas, opções avançadas e gerenciamento da garrafa" src="https://github.com/user-attachments/assets/1bfebf64-8ad9-4d47-b083-0e8ef4b052b9" />

### Escolha do tema, no canto de cada janela

<img width="579" height="572" alt="Paleta com os onze temas e o ajuste de escala, aberta pelo botão de três pontinhos" src="https://github.com/user-attachments/assets/e3ab2149-8b5f-4ab0-95fc-ad37eff11929" />

### Novo documento

<img width="3440" height="1440" alt="Tela Novo do Excel em português, com os modelos de planilha" src="https://github.com/user-attachments/assets/a2559c1f-16a5-4332-883f-3f754d5642b5" />

### Atualização para o idioma Português do Brasil

<img width="654" height="319" alt="Instalador do Office com a mensagem Aplicando atualizações" src="https://github.com/user-attachments/assets/7353b8eb-fba6-43a9-bd06-c4dbbed77e95" />

### Planilha aberta

<img width="3440" height="1440" alt="Planilha aberta no Excel em português, com o tema escuro" src="https://github.com/user-attachments/assets/0908cac3-3d26-47c5-b926-07694c9cae57" />

## Instalação

Baixe o `.deb` em [Releases](https://github.com/borges-tecnologias/WinePro-Office365/releases) (Ubuntu 26.04, 64 bits) e instale:

```sh
sudo apt install ./wine.1.0-build-027_Office_365_amd64.deb
```

O pacote instala:

- `/opt/wine-1.0/` – o Wine completo, o `winebottle` e o `winebottle-gui`
- `/usr/bin/winebottle` – o gerenciador de garrafas pela linha de comando
- `/usr/bin/winebottle-gui` – o aplicativo gráfico
- `/usr/bin/wine-1.0`, `winecfg-1.0`, `regedit-1.0`, `msiexec-1.0`, … – os comandos do Wine com sufixo, para conviver com outro Wine instalado
- entradas no menu: **Wine 1.0 Garrafas** e a associação de arquivos `.exe`/`.msi`

Para remover: `sudo apt remove wine-1.0` (as suas garrafas ficam em `~/.local/share/winebottles`).

## O aplicativo Wine 1.0 Garrafas

Abra **Wine 1.0 Garrafas** no menu de aplicativos (ou rode `winebottle-gui`).

- **Barra lateral:** todas as garrafas, com a cor da predefinição; a estrela marca a garrafa padrão.
- **Página da garrafa:**
  - **Executar programa…** roda um instalador ou `.exe`. Você também pode arrastar arquivos para a janela.
  - **Programas** mostra o que foi instalado. Clique para abrir; com o botão direito, crie um atalho no menu.
    A lista se atualiza sozinha ao instalar ou desinstalar, sem reabrir o aplicativo.
  - **Compatibilidade:** versão do Windows, renderizador, fontes do sistema, suavização, área de trabalho virtual e escala.
  - **Ferramentas:** configuração do Wine, explorador, gerenciador de tarefas, registro e painel de controle.
  - **Avançado:** registro de depuração, substituição de DLLs e variáveis de ambiente.
  - **Gerenciar:** garrafa padrão, backup, encerrar programas e apagar.
- **Nova garrafa (Ctrl+N):** escolha o nome, a finalidade (Padrão, Jogos, Escritório ou Legado) e a versão do Windows.
- **Menu principal:** executar programa (Ctrl+O), restaurar backup, verificação do sistema, atualizações e sobre.
- **Atualizações:** ao abrir, o aplicativo consulta a última versão no GitHub e mostra a sua e a publicada.
  Se houver uma nova, **Atualizar** (na faixa ou no menu) baixa, confere o SHA-256, pede a senha de
  administrador, instala e reabre o aplicativo. Feche antes os programas do Windows. Quem tem a build 026
  ou anterior precisa instalar a 027 à mão uma vez.

O aplicativo não guarda estado próprio: toda mudança passa pelo comando
`winebottle`, então a linha de comando e a interface sempre concordam.

## Linha de comando

```sh
winebottle doctor                       # o sistema está pronto?
winebottle create jogos --preset gaming # cria uma garrafa para jogos
winebottle run jogos ~/Downloads/setup.exe
winebottle shortcut jogos 'C:\Games\Jogo\jogo.exe' "Meu Jogo"
```

## Comandos do `winebottle`

### Garrafas

| Comando | O que faz |
|---|---|
| `create NOME [--winver VER] [--preset P]` | cria uma garrafa (padrão: Windows 10, predefinição `default`) |
| `list` | lista as garrafas (`*` marca a padrão) |
| `info [NOME]` | mostra caminho, tamanho e configurações |
| `default [NOME]` | mostra ou define a garrafa padrão |
| `delete NOME [--yes]` | apaga a garrafa |
| `backup NOME [ARQUIVO]` | salva a garrafa num `.tar.gz` |
| `restore ARQUIVO [NOVONOME]` | restaura uma garrafa de um backup |

### Executar programas

| Comando | O que faz |
|---|---|
| `run NOME PROGRAMA [ARGS]` | executa `.exe`, `.msi`, `.bat` ou `.lnk` |
| `open ARQUIVO` | executa na garrafa padrão (usado pelo duplo clique) |
| `shortcut NOME PROGRAMA [RÓTULO]` | cria atalho no menu de aplicativos |
| `kill [NOME]` | encerra todos os programas da garrafa |
| `shell [NOME]` | abre um terminal com o ambiente da garrafa (`WINEPREFIX` etc.) |
| `config`, `regedit`, `taskmgr`, `control`, `explorer` `[NOME]` | ferramentas do Wine na garrafa |

### Configurações (`winebottle set NOME CHAVE VALOR`)

| Chave | Valores | Efeito |
|---|---|---|
| `winver` | `win11` `win10` `win81` `win8` `win7` `vista` `winxp64` `winxp` | versão do Windows informada aos programas |
| `renderer` | `vulkan` `gl` `gdi` | backend do Direct3D (wined3d) |
| `desktop` | `1920x1080` ou `off` | janela de área de trabalho virtual |
| `dpi` | `72`–`480` | escala de fontes e interface |
| `fonts` | `system` `wine` | fonte e tamanho do sistema (padrão) ou a Tahoma original do Wine |
| `fontsmoothing` | `on` `off` | suavização de fontes (ClearType) |
| `override` | `dll=n,b`, `dll=b`, `dll=d` | substituição de DLL (ex.: `d3d11=n,b` para DXVK) |
| `preset` | `default` `gaming` `office` `legacy` | reaplica uma predefinição |
| `debug` | canais do `WINEDEBUG` | ex.: `+seh,err+all` para depurar |
| `perf` | `on` `off` | fluxo de comandos multithread (CSMT) e logs do Vulkan silenciados (padrão: `on`) |
| `theme` | `dark` `light` `aero-dark` | tema dos diálogos e controles: cinza-escuro (padrão), claro ou Aero escuro |
| `env` | `CHAVE=VALOR` | variável de ambiente extra para a garrafa |

### Predefinições

- **default** – Windows 10, fontes do sistema, Direct3D sobre Vulkan, tema cinza-escuro.
- **gaming** – Direct3D sobre Vulkan, captura do mouse em tela cheia, desempenho ligado, tema cinza-escuro.
- **office** – Direct3D sobre OpenGL (mais estável para aplicativos 2D), suavização de fontes, tema cinza-escuro.
- **legacy** – Windows 7, sem suavização, OpenGL: para programas antigos, tema cinza-escuro.

## Tema escuro dos programas do Windows

Por padrão, as garrafas usam um tema **cinza-escuro** (não preto puro, para
não pesar): diálogos nativos, botões, menus, barras de rolagem e caixas de
texto usam cinzas escuros com texto claro, e programas que consultam o modo
escuro do Windows (`ShouldAppsUseDarkMode`) recebem “escuro”. O Wine não tem
um modo escuro próprio para controles clássicos: isso é feito pelas cores de
sistema do registro (`Control Panel\Colors`) e pelo sinalizador
`AppsUseLightTheme`, desativando o tema Aero, que sobrescreveria as cores.

Programas que pintam o próprio fundo (muitos jogos e aplicativos modernos)
não mudam — eles têm que suportar o tema por conta própria. Para voltar ao
claro (tema Aero): `winebottle set NOME theme light`, ou desligue **Tema
escuro (cinza)** no aplicativo. O seletor WinRT theme do *Configuração do
Wine* também aplica as mesmas paletas, nos dois sentidos.

Com um programa aberto, clique nos **três pontinhos** na barra de título,
ao lado dos botões da janela, para trocar o tema na hora, sem reabrir. Os botões **−** e **+** mudam a
escala (DPI) de 10% em 10%, e ela vale na hora, também nos programas abertos (os antigos ficam nítidos ao reabrir). O clique
direito encerra o botão.

## Desempenho

- **Renderizador Vulkan** é o padrão (o padrão do Wine, `auto`, cai para
  OpenGL). Use `winebottle set NOME renderer gl` se um programa específico
  funcionar melhor com OpenGL.
- **CSMT** (`WINE_D3D_CONFIG=csmt=0x1`) e logs do vkd3d silenciados quando
  `WINEDEBUG=-all` são aplicados automaticamente a garrafas novas e
  existentes; desligue com `winebottle set NOME perf off` ou no interruptor
  **Desempenho** do aplicativo.
- **ntsync:** o pacote carrega o módulo do kernel na instalação e a cada
  inicialização (`/usr/lib/modules-load.d/wine-1.0-ntsync.conf`); o Wine o
  usa automaticamente quando `/dev/ntsync` existe.

## Fontes iguais às do sistema

Por padrão o Wine desenha os programas com a Tahoma a 96 DPI, por isso o texto
fica menor e diferente do Ubuntu. Com **Fontes do sistema** (ligado em toda
garrafa nova, exceto a predefinição Legado) a garrafa:

- usa a fonte da interface do sistema (por exemplo Inter ou Ubuntu Sans) nos
  diálogos, menus, títulos e mensagens dos programas do Windows;
- calcula a escala (DPI) para o texto dos programas ter o mesmo tamanho do texto
  do sistema, respeitando o fator de texto e a escala fracionária do GNOME;
- segue a suavização do sistema (subpixel RGB/BGR ou tons de cinza);
- faz os programas desenharem direto nessa escala, em vez de serem esticados (borrados).

Em garrafas criadas antes desta versão, ligue **Fontes do sistema** no aplicativo
ou rode `winebottle set NOME fonts system`. Se mudar a fonte do sistema, aplique de
novo. Programas que já estavam abertos precisam ser reabertos.
`winebottle set NOME fonts wine` volta exatamente ao visual original do Wine.

## Microsoft 365 / Office

```sh
winebottle create office --preset office
winebottle run office ~/Downloads/OfficeSetup.exe
```

Depois, no Word: **Sign in** → **Work or school account**. É preciso ter uma conta com
licença; esta distribuição não ativa o Office. Os problemas conhecidos estão no
`CHANGELOG.md`, e as soluções mais comuns no `INSTRUCOES.md`.

## Dicas de compatibilidade

- **Jogos DirectX 9/10/11:** para o melhor desempenho, instale o
  [DXVK](https://github.com/doitsujin/dxvk) na garrafa (copiando as DLLs para
  `drive_c/windows/system32` e `syswow64`) e use
  `winebottle set NOME override d3d11=n,b` (repita para `d3d9`, `d3d10core`, `dxgi`).
- **ntsync:** o pacote já carrega o módulo; se `/dev/ntsync` faltar,
  `sudo modprobe ntsync` acelera a sincronização e melhora o desempenho
  em jogos. O `doctor` indica se está ativo.
- **Bibliotecas do Windows** (vcrun, .NET, fontes core): use o
  [winetricks](https://github.com/Winetricks/winetricks) dentro do `winebottle shell NOME`.
- **Uma garrafa por aplicativo importante** evita que a configuração de um quebre o outro.
- **Logs:** `winebottle set NOME debug err+all` e depois `winebottle run …` no terminal.

## Compilar a partir do código-fonte

O passo a passo, com as dependências, os testes e o empacotamento, está no
[INSTRUCOES.md](INSTRUCOES.md).

| Documento | Conteúdo |
|---|---|
| [ARQUITETURA.md](ARQUITETURA.md) | como tudo se encaixa e o que foi alterado no Wine |
| [INSTRUCOES.md](INSTRUCOES.md) | compilar, testar, empacotar e resolver problemas |
| [CHANGELOG.md](CHANGELOG.md) | mudanças e problemas conhecidos de cada versão |
| [CLAUDE.md](CLAUDE.md) | regras para o Claude Code e o OpenCode |

Os arquivos próprios desta distribuição ficam em `tools/bottles/`:

| Arquivo | Papel |
|---|---|
| `winebottle` | linha de comando (Bash); a única fonte de verdade sobre as garrafas |
| `winebottle-gui` | aplicativo GTK 4 / libadwaita (Python); chama o `winebottle` |
| `icons/org.winebottle.Manager.svg` | ícone do aplicativo |
| `*.desktop` | entradas do menu e associação de arquivos `.exe`/`.msi` |
| `wine-theme-picker.c` | botão de três pontinhos (temas e escala) nas janelas dos programas |
| `test-theme-picker.sh` | confere que o botão fica preso à janela ao mover e redimensionar |
| `build-deb.sh` | gera o pacote `.deb` a partir da árvore compilada |

O aplicativo precisa de `python3-gi`, `gir1.2-gtk-4.0` e `gir1.2-adw-1` (libadwaita 1.7 ou mais novo).

## Licença

| Parte | Licença |
|---|---|
| Wine, incluindo as alterações feitas nele | GNU LGPL 2.1 ou posterior: [LICENSE](LICENSE), [COPYING.LIB](COPYING.LIB) |
| `tools/bottles/` e a documentação própria (`README`, `CHANGELOG`, `ARQUITETURA`, `INSTRUCOES`, `CLAUDE` e a skill) | MIT: [LICENSE-MIT](LICENSE-MIT) |

O `.deb` contém as duas partes. O código-fonte correspondente está neste repositório.

Esta distribuição não é afiliada à Microsoft, à CodeWeavers nem ao projeto WineHQ.
Microsoft 365 e Office são marcas da Microsoft; nenhum programa dela é distribuído aqui.
O README original do Wine está em `documentation/README.upstream.md`.
