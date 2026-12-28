# Wine 1.0 – instruções para agentes

Distribuição própria do **Wine 12.0-rc2** com gerenciador de garrafas (`winebottle`),
temas escuros e suporte ao Microsoft 365. Lido pelo Claude Code e pelo OpenCode.

Este arquivo fica em `wine/`; `../CLAUDE.md` é um link para ele. Salvo indicação,
os caminhos são relativos a `wine/`.

## Onde está cada coisa

| Preciso de… | Leia |
|---|---|
| Entender as partes, o que foi alterado no Wine e por quê | `ARQUITETURA.md` |
| Preparar a máquina, compilar, testar, empacotar, instalar | `INSTRUCOES.md` |
| Estado atual e problemas em aberto | seção mais recente do `CHANGELOG.md` |
| Uso pelo usuário final | `README.md` |
| Roteiro para corrigir um defeito ou lançar uma build | skill `wine-letsgo` (`.claude/skills/wine-letsgo/SKILL.md`) |

- `wine/`: código-fonte e repositório Git. `../build/`: árvore compilada, fora do Git.
- `/opt/wine-1.0`: versão instalada. `~/.local/share/winebottles`: garrafas do usuário.

## Ao começar uma sessão

1. `winebottle version` e o topo do `CHANGELOG.md`: qual é a build atual.
2. `git status --short | grep -v '\.bmp$'`: o que ainda não foi commitado.
3. **Se `dlls/jscript/intl.c` não existir**, esta cópia é a base original, sem as
   mudanças das builds 003 em diante. Pare e avise o usuário antes de refazer algo.

## Regras

- Responda em **português**, de forma objetiva.
- Verifique executando (captura de tela, pixels, registro, testes), nunca por suposição.
- Não invente variáveis de ambiente nem APIs: confira no fonte.
- Só faça commit ou push quando o usuário pedir.
- Ache a causa antes de corrigir. Corrija no Wine, não com um remendo por aplicativo,
  sempre que der.
- Mudança em DLL leva teste em `dlls/<dll>/tests/`, que deve falhar sem a correção.
- Siga o estilo do arquivo em volta. Comentários em inglês no código do Wine.
- Nunca simule ativação ou licença do Office.
- Nunca grave senha ou token em arquivo, log ou documento. Com `WINEDEBUG` ligado,
  o que é digitado pode ir parar no log.

## Não faça

- Não teste na garrafa real do usuário (`office`, `teste`): use um prefixo próprio.
- Não abra um programa em outro `DISPLAY` numa garrafa que já está em uso: ele cai.
- Não encerre processos que você não iniciou, nem use `pkill` amplo.
- Não apague garrafas, `.deb` ou arquivos do usuário sem perguntar.
- A garrafa `teste` deve terminar sempre com `theme=dark`.
- Não capture pelo Wayland (não funciona com janelas do Wine): use Xvfb.

## Comandos essenciais

```sh
make -C ../build -j"$(nproc)"                             # compilar
cd ../build && WINEPREFIX=/tmp/pfx xvfb-run -a \
  ./wine dlls/d2d1/tests/x86_64-windows/d2d1_test.exe d2d1  # testar (também em i386-windows)
WINEPREFIX=/tmp/pfx ../build/server/wineserver -k         # encerrar o prefixo de teste
bash tools/bottles/build-deb.sh ../build dist             # empacotar
sudo dpkg -i dist/wine.1.0-build-NNN_amd64.deb            # instalar
winebottle doctor                                         # conferir
```

## Ao lançar uma build

A versão aparece em quatro arquivos: `tools/bottles/{build-deb.sh,winebottle,winebottle-gui}`
e `README.md`. Atualize também o `CHANGELOG.md`. Se mudar a estrutura, o
`ARQUITETURA.md`; se mudar um procedimento, o `INSTRUCOES.md`.
