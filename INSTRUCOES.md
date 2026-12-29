# Instruções

Como preparar, compilar, testar, empacotar e instalar. Os comandos partem da pasta
`wine/`, salvo indicação.

## 1. Começar do zero

### Obter o código

```sh
mkdir letsgo && cd letsgo
git clone https://github.com/borges-tecnologias/WinePro-Office365.git wine
```

Os pacotes `.deb` prontos ficam em *Releases*, não no Git.

### Instalar as dependências

Testado no Ubuntu 26.04 com GCC 15.2 e MinGW 13:

```sh
sudo apt install build-essential flex bison gettext autoconf \
  gcc-mingw-w64-x86-64 gcc-mingw-w64-i686 g++-mingw-w64-x86-64 g++-mingw-w64-i686 \
  libx11-dev libxext-dev libxrender-dev libxrandr-dev libxi-dev libxcursor-dev \
  libxcomposite-dev libxinerama-dev libxfixes-dev libxxf86vm-dev libxkbcommon-dev \
  libxkbregistry-dev libwayland-dev libvulkan-dev libgl-dev libegl-dev \
  libfreetype-dev libfontconfig-dev libgnutls28-dev libdbus-1-dev libudev-dev \
  libpulse-dev libasound2-dev libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev \
  libavcodec-dev libavformat-dev libavutil-dev libsdl2-dev libusb-1.0-0-dev \
  libcups2-dev libsane-dev libgphoto2-dev libpcsclite-dev libva-dev libdrm-dev \
  libv4l-dev ocl-icd-opencl-dev libkrb5-dev
sudo apt install xvfb scrot xdotool x11-utils    # só para os testes visuais
```

### Configurar e compilar

```sh
mkdir -p ../build && cd ../build
../wine/configure --prefix=/opt/wine-1.0 --enable-archs=i386,x86_64
make -j"$(nproc)"
```

No fim do `configure`, avisos sobre `libcapi20` e `libnetapi` são esperados.

### Preparar o agente

Para que o Claude Code e o OpenCode achem as instruções ao abrir a pasta `letsgo/`:

```sh
cd ..    # letsgo/
ln -s wine/CLAUDE.md CLAUDE.md
mkdir -p .claude && ln -s ../wine/.claude/skills .claude/skills
```

Abrindo direto em `wine/`, os links não são necessários.

## 2. Dia a dia

Depois de editar, recompile tudo ou só uma DLL:

```sh
make -C ../build -j"$(nproc)"
make -C ../build -j"$(nproc)" dlls/d2d1/all
```

Ao acrescentar um arquivo-fonte, inclua-o no `Makefile.in` da pasta; o `make` refaz o
resto. As imagens `black_*.bmp` do Aero Dark não são editadas à mão: mude e rode
`dlls/aero.msstyles/make_black.py`.

## 3. Testar

Use sempre um prefixo próprio, nunca uma garrafa:

```sh
cd ../build
export WINEPREFIX=/tmp/pfx-teste WINEDEBUG=-all
./wine wineboot -u
for a in x86_64 i386; do
  xvfb-run -a ./wine dlls/d2d1/tests/$a-windows/d2d1_test.exe d2d1
done
./server/wineserver -k
```

O último argumento é o nome do arquivo de teste (`tests/d2d1.c`). Sem ele, o programa
lista os disponíveis. O resultado bom termina em `0 failures`.

| DLL | Testes | Resultado na build 022 |
|---|---|---|
| `d2d1` | `d2d1` | 0 falhas |
| `jscript` | `run`, `jscript`, `caller` | 0 falhas |
| `mshtml` | `script` | 0 falhas; exige o Gecko da arquitetura, senão espera uma janela |
| `windows.web` | `web` | 0 falhas |
| `dxgi` | `dxgi` | 62 falhas esperadas no Xvfb (63 sem a correção do `Present1`) |

Para o `dxgi`, compare as falhas com as da build anterior, e não com zero. Quase todas
são de troca de resolução, que o Xvfb não faz.

## 4. Empacotar e instalar

O passo a passo com a troca de versão está na skill, em
`.claude/skills/wine-letsgo/SKILL.md`, seção 5. Resumo:

```sh
bash tools/bottles/build-deb.sh ../build dist
sudo dpkg -i dist/wine.1.0-build-NNN_amd64.deb
winebottle version && winebottle doctor
```

A pasta `dist/` fica fora do Git. Para publicar, envie antes o código daquela versão,
porque a LGPL exige que ele acompanhe o `.deb`:

```sh
git push origin main
gh release create v1.0-build-NNN dist/ARQUIVO.deb --target main --title "..." --notes "..."
```

O aplicativo avisa os usuários pela **última Release**: a tag precisa ser `v` mais a versão
(`v1.0-build-NNN`) e o arquivo precisa terminar em `_amd64.deb`. Sem a Release, ninguém é avisado.

## 5. Microsoft 365 / Office

```sh
winebottle create office --preset office
winebottle run office ~/Downloads/OfficeSetup.exe
```

A garrafa pode ter outro nome. Os ajustes de registro do Office valem para todas, pois
vêm do `wine.inf`.

**Entrar na conta:** abra o Word, **Sign in**, **Work or school account**. A página é a
da Microsoft, pela web. Sem uma conta com licença, o Office abre, mas não deixa editar.

**Garrafa criada antes de atualizar o pacote:** feche os programas e atualize-a:

```sh
winebottle kill office
WINEPREFIX=~/.local/share/winebottles/office/prefix /opt/wine-1.0/bin/wine wineboot -u
```

## 6. Problemas comuns

| Sintoma | O que fazer |
|---|---|
| Erro `7q6ca` / `-2147221164` ao entrar na conta | garrafa anterior à build 020: atualize-a com `wineboot -u` |
| Word fecha 1 minuto depois de abrir | pacote anterior à 021: instale o atual e atualize a garrafa |
| Áreas pretas no Word ou no Excel | pacote anterior à 022 |
| "O Office já está sendo instalado" | `winebottle kill office` e tente de novo |
| Word pergunta se quer abrir em modo de segurança | responda **Não** |
| `dpkg` diz que está bloqueado | outro `apt` em uso: espere e repita |
| Programa não abre | `winebottle set NOME debug err+all`, abra pelo terminal e depois volte para `-all` |
| Janela do Wine sai preta na captura | não use o Wayland: siga a seção 1 da skill |
