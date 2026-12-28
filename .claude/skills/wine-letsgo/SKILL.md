---
name: wine-letsgo
description: Roteiro para corrigir, testar e lançar builds desta distribuição do Wine (winebottle, temas, Office). Use quando um programa do Windows falhar, fechar, travar ou desenhar errado no Wine, quando for preciso implementar uma API ou DLL que falta, ou para gerar, empacotar e instalar uma nova build .deb.
---

# Corrigir e lançar uma build do Wine

Os caminhos são relativos a `wine/`. Regras gerais em `CLAUDE.md`, preparação da
máquina em `INSTRUCOES.md`, partes já alteradas em `ARQUITETURA.md`.

## 1. Reproduzir num ambiente isolado

Nunca na garrafa do usuário. Para programas já instalados, copie a garrafa:

```sh
T=$(mktemp -d); cp -a ~/.local/share/winebottles/office/prefix "$T/pfx"
Xvfb :97 -screen 0 1280x900x24 >/dev/null 2>&1 & XV=$!
export WINEPREFIX="$T/pfx" DISPLAY=:97; unset WAYLAND_DISPLAY
WINEDEBUG=err+all,fixme+all ../build/wine 'C:\caminho\app.exe' >"$T/log" 2>&1 &
sleep 30; scrot -o "$T/tela.png"
```

- Feche a garrafa antes de copiar (`winebottle kill office`, com o aval do usuário).
- `Documentos` e outras pastas da cópia são links para as pastas **reais** do usuário.
- A cópia pode conter a conta conectada do usuário: apague-a no fim.
- Sem gerenciador de janelas, o primeiro clique só ativa a janela. Clique duas vezes
  antes de digitar com `xdotool`.
- Tire mais de uma captura: preto aos 20 s pode ser só o programa abrindo.

## 2. Achar a causa

| Sintoma | Comece por |
|---|---|
| Fecha sozinho | última linha `err:`/`fixme:` antes da queda; `WINEDEBUG=+seh,+loaddll` |
| `0xc06d007f` | função que falta numa DLL: compare com o `.spec` |
| `0x80040154` / `-2147221164` | classe COM/WinRT não registrada: `WINEDEBUG=+combase,+ole` |
| Instalador do Office para | logs `NOMEDAMAQUINA-data-hora.log` em `drive_c/users/*/AppData/Local/Temp` e a mensagem com o código |
| Área preta ou texto sumido | `WINEDEBUG=+d2d,+dxgi,+d3d11`; veja o passo 3 |
| Página de login em branco | `WINEDEBUG=+jscript,+mshtml`; objeto JavaScript que falta |
| Cor antiga após trocar tema | `win32u` (cache de cores), `uxtheme`, `comctl32` |

Para um log legível, force **um** evento (um clique, um redesenho) e leia só as linhas
geradas a partir dali.

**Foi regressão?** Compare com a DLL de uma build anterior, sem recompilar:

```sh
dpkg-deb --fsys-tarfile dist/wine.1.0-build-021_amd64.deb |
  tar -xO --wildcards '*/x86_64-windows/d2d1.dll' > "$T/d2d1.dll"
cp "$T/d2d1.dll" "$WINEPREFIX/drive_c/windows/system32/"   # só na cópia
```

## 3. Problemas de desenho: lições já pagas

- Se só aparece o que mudou e o resto fica preto, suspeite de `Present1` com `DirtyRects`.
- Se um bitmap do Direct2D sai preto, confira se ele tem SRV
  (`D2D1_BITMAP_OPTIONS_CANNOT_DRAW` impede de desenhar).
- Uma correção que "não resolveu" pode ser a certa para **outro** defeito. Teste-a
  isolada antes de descartar.
- `DisableHardwareAcceleration=0` no Office troca um defeito por outro: faltam ícones e
  textos, porque o Wine não compartilha texturas entre dispositivos.

## 4. Corrigir

1. Escreva o teste em `dlls/<dll>/tests/` e veja-o falhar.
2. Faça a menor correção na causa. Função nova: `.c`, `.spec` e cabeçalho em `include/`.
   Classe WinRT nova: `.idl` em `include/`, `classes.idl` da DLL e `main.c`.
3. `make -C ../build -j"$(nproc)"`: sem avisos novos.
4. Rode o teste em `x86_64-windows` **e** `i386-windows`.
5. Repita o passo 1 e confira na captura.

Se três correções seguidas falharem, pare e reveja a hipótese com o usuário.

## 5. Lançar

```sh
V=023; A=$(sed -n 's/^VERSION=1.0-build-//p' tools/bottles/build-deb.sh)
sed -i "s/build-$A/build-$V/g" tools/bottles/{build-deb.sh,winebottle,winebottle-gui} README.md
# escreva a entrada 1.0-build-$V no CHANGELOG.md (Corrigido / Adicionado / Problemas conhecidos)
make -C ../build -j"$(nproc)"
bash tools/bottles/build-deb.sh ../build dist
sudo dpkg -i "dist/wine.1.0-build-${V}_amd64.deb"
winebottle version && winebottle doctor
```

O `doctor` pode mostrar um aviso de Vulkan que já existia. Depois, repita o teste
visual com `/opt/wine-1.0/bin/wine`, e não só com a árvore compilada.

Mudou o `loader/wine.inf.in` ou registrou uma classe? Cada garrafa existente precisa de
`wineboot -u`:

```sh
WINEPREFIX=~/.local/share/winebottles/office/prefix /opt/wine-1.0/bin/wine wineboot -u
```

## 6. Limpar e relatar

```sh
../build/server/wineserver -k; kill $XV; rm -rf "$T"
grep ^theme= ~/.local/share/winebottles/teste/bottle.conf   # theme=dark
```

No relato: o que funciona e como foi verificado, o que continua com defeito, o que não
foi testado e onde está o `.deb`.
