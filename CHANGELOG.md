# Changelog

Todas as mudanças relevantes desta distribuição são registradas aqui.
O formato segue o [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/).

## [Não lançado]

## [1.0-build-027] - 2026-12-29

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Adicionado

- **Atualização pelo próprio aplicativo de garrafas.** Ao abrir, ele consulta a última
  Release no GitHub e mostra a versão instalada e a publicada. Se houver uma nova, o
  botão **Atualizar** (numa faixa e no menu principal) baixa o `.deb`, confere o
  SHA-256 calculado pelo GitHub, instala e reabre o aplicativo. O menu também tem
  **Verificar atualizações**.
- `tools/bottles/test-update.py`: testa a verificação e o download, sem rede.

### Corrigido

- O pacote recomenda `mesa-vulkan-drivers` e `vulkan-tools`, que o `apt` instala junto.
  Antes, a verificação do sistema pedia para instalá-los à mão.

## [1.0-build-026] - 2026-12-28

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Adicionado

- **A escala (DPI) muda na hora**, com os programas abertos, pelo **−** e **+** da
  paleta, pelo aplicativo de garrafas, por `winebottle set NOME dpi` e pelo
  `winecfg`. Programas modernos (Office, Firefox) se redesenham nítidos; os antigos
  são ampliados e ficam nítidos ao reabrir.

### Corrigido

- **O Firefox fechava ao abrir.** Eram três faltas no Wine e uma corrida:
  - `d3d11`: `IDXGIKeyedMutex` nas texturas compartilhadas;
  - `userenv`: `DeriveAppContainerSidFromAppContainerName`;
  - `kernelbase`: `AppContainerRegisterSid` e `AppContainerUnregisterSid`, que só
    respondem "não implementado";
  - `dwrite`: duas threads podiam carregar a mesma tabela da fonte ao mesmo tempo.
- **Excel com blocos pretos no lugar do `fx` e das setas** em escala diferente de
  100%: a `d2d1` ignorava `D2D1_UNIT_MODE_PIXELS` na matriz, no recorte e no texto.
- `win32u`: `WM_DPICHANGED` leva o retângulo sugerido também entre processos.

### Problemas conhecidos

- Excel: o nome da planilha não aparece na aba em escala diferente de 100%, e um
  retângulo claro pode sobrar no fim da barra de fórmulas ao mudar a escala.
- Firefox: sem o isolamento por "app container" do Windows, que o Wine não tem.
- Firefox: os ícones de minimizar, maximizar e fechar aparecem como quadradinhos, e
  os balões têm cantos pretos.

## [1.0-build-025] - 2026-12-28

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **O botão de três pontinhos cobria o conteúdo do programa.** Em janelas com
  barra de título do GNOME, ele agora fica na própria barra, ao lado dos botões
  de minimizar e fechar, inclusive ao maximizar.

## [1.0-build-024] - 2026-12-28

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **O lápis de temas corria atrás da janela** ao arrastá-la: era uma janela
  separada, reposicionada a cada 150 ms. Agora a `winex11` o torna parte da
  janela do programa, e os dois se movem juntos.
- `winex11`: a posição de uma janela embutida ficava errada até o próximo
  movimento, e o que ela desenhava só aparecia no evento seguinte.

### Adicionado

- Escala (DPI) na paleta das janelas, com **−** e **+** de 10% em 10%. Vale para
  os programas abertos depois, e também aparece no aplicativo de garrafas.
- `tools/bottles/test-theme-picker.sh`: confere que o botão fica preso à janela.
- Documentação para continuar o projeto com o Claude Code ou o OpenCode:
  `ARQUITETURA.md`, `INSTRUCOES.md`, `CLAUDE.md` e a skill `wine-letsgo`.
- Licença MIT (`LICENSE-MIT`) para `tools/bottles/` e a documentação própria.
  O Wine continua sob a LGPL.

### Alterado

- O lápis virou um botão de três pontinhos, com a cor da janela, e a lista de
  temas virou uma paleta de círculos.
- `README.md`: versão correta no título, seção do Office, capturas de tela e
  `aero-dark`.

### Problemas conhecidos

- Em janelas estreitas do Office, o botão pode encostar no nome do documento.
- A paleta não fecha ao clicar na área de trabalho vazia; feche com Esc, com
  outro clique no botão ou clicando em qualquer janela.
- Com o driver Wayland (desligado por padrão), o botão ainda segue a janela com
  atraso.

## [1.0-build-023] - 2026-12-28

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **Atualizar o Office terminava em "Algo deu errado"**, e por isso não era
  possível instalar idiomas em Opções > Idioma. Eram quatro defeitos:
  - a `urlmon` não liberava o arquivo baixado (erro 30015);
  - a `rstrtmgr` era só um esqueleto, e o Office não sabia quais programas
    fechar (erro 30147-26);
  - a `ntdll` recusava todo descritor de segurança válido, e o registro virtual
    do Office era gravado vazio;
  - os serviços rodavam na sessão do usuário, e o pedido para fechar os
    programas abria numa área invisível.
- **Mensagens do instalador do Office ilegíveis no tema escuro**: o `SysLink`
  ignorava a cor de texto definida pelo programa.
- Caixinhas em volta de textos do Office: caracteres de direção (U+202A, U+202C
  e outros) eram desenhados.
- `winebottle backup` e `restore` perdiam os links do Office, que não abria
  depois de restaurado. Backups feitos antes desta versão continuam sem eles.

### Alterado

- Serviços rodam na sessão 0, como no Windows desde o Vista. Os programas do
  usuário continuam na sessão 1.

### Problemas conhecidos

- Os botões de minimizar e fechar do instalador do Office ficam escuros no tema
  escuro: o próprio Office usa a cor de botão do sistema.

## [1.0-build-022] - 2026-12-28

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **A grade do Excel ficava preta**, assim como a barra de fórmulas e as
  caixas de nome e tamanho da fonte do Office: a `d2d1` marcava como "não pode
  ser desenhado" todo bitmap criado a partir de outro com `CreateSharedBitmap`.
- **Faixa de opções e página do Word pretas ao abrir ou digitar**: a `dxgi`
  ignorava os `DirtyRects` do `Present1`, e só a parte alterada aparecia. Agora
  o restante vem do quadro anterior.

### Problemas conhecidos

- Excel: o nome da planilha não aparece na aba, e restam pequenos blocos pretos
  ao lado da barra de fórmulas.
- Word: F12 não abre o "Salvar como"; use Arquivo > Salvar como.
- Painéis do Office feitos em React Native ficam sem rede (`HttpClient` só
  existe como esqueleto).

## [1.0-build-021] - 2026-12-28

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **Word fechava sozinho cerca de um minuto depois de abrir um documento com
  a conta conectada**: o Office cria `HttpClient` e `HttpBaseProtocolFilter`
  do WinRT, que não existiam, e encerra o processo quando falta a classe. O
  `windows.web` agora tem as duas.

### Problemas conhecidos

- As requisições feitas por essas classes sempre falham, então painéis do
  Office que dependem delas (feitos em React Native) ficam sem dados da rede.

## [1.0-build-020] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **Entrar com a conta no Office falhava com a tag `7q6ca`, código
  `-2147221164`**: o Office pedia o gerenciador de contas do Windows, que o
  Wine não tem. As garrafas agora usam a tela de login pela web
  (`DisableOneAuth`).
- **A página de login de conta pessoal ficava em branco**: o `jscript` não
  tinha o objeto `Intl`. Ele usa sempre o idioma do usuário e ignora os
  idiomas e opções pedidos pela página.

## [1.0-build-019] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **Word fechava com a exceção `0xc06d007f`**: o Office usa
  `CalculatePopupWindowPosition` para posicionar menus e balões, e a
  `user32` não tinha essa função.
- `kernel32`: `OfferVirtualMemory` e `ReclaimVirtualMemory`, usadas pelo
  Excel. `user32`: `InheritWindowMonitor` (só responde sucesso).

### Problemas conhecidos

- Sem entrar em uma conta com licença, o próprio Office bloqueia a edição
  ("Editing in Word has been disabled").
- No Word, os painéis Help e Contact Support não abrem.

## [1.0-build-018] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Adicionado

- **O Microsoft 365/Office instala até o fim**, e o Word, o Excel e o
  PowerPoint abrem. Sem uma conta ou assinatura, eles aparecem como
  "Unlicensed Product": o Wine guarda as licenças do Office, mas **não
  ativa** nada.
- `sppc`: licenças instaladas, listadas e removidas.
- `appxdeploymentclient`: interface `IPackageManager6` (só respostas de
  "não implementado").
- `combase`: `CoRegisterActivationFilter`, usado pelo Office para bloquear
  componentes perigosos em documentos.
- `vcruntime140`: `__C_specific_handler_noexcept`; `kernel32`:
  `SetFileShortNameW` e `FindPackagesByPackageFamily`.
- `msxml`: função `ms:string-compare` do XPath.

### Corrigido

- **Office parava em "Atualizando, aguarde um momento"**: o XPath do
  `msxml` não reconhecia funções com prefixo e errava qualquer número
  negativo.
- **Word fechava ao abrir um documento**: o `virtdisk` dizia que o disco
  era virtual sem dar os dados.
- **PowerPoint reclamava de falta de recursos**: programas que trazem a
  própria `riched20.dll` agora usam a deles.

### Problemas conhecidos

- A aceleração gráfica do Office vem desligada, porque com ela os textos
  não aparecem.
- No Word, os campos de nome e tamanho da fonte podem aparecer pretos.

## [1.0-build-017] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **Instalador do Microsoft 365/Office parava no erro 30175-45:** o
  `msxml` recusava os esquemas XML do Office. Agora aceita esquemas
  declarados em UTF-16, esquemas que importam uns aos outros e `\uXXXX`
  dentro de colchetes nas expressões regulares.

### Problemas conhecidos

- O Office **ainda não termina de instalar**: para no erro 30015-11,
  porque o Wine não tem o serviço de licenças da Microsoft
  (`sppc.dll`, função `SLInstallLicense`).

## [1.0-build-016] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **Instalador do Microsoft 365/Office travava** e, nas tentativas
  seguintes, dizia que o Office já estava sendo instalado (erro 0-2035):
  o serviço do Office caía ao verificar assinaturas digitais, porque o
  `wintrust` escrevia em memória que o programa já tinha liberado.

## [1.0-build-015] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **`winecfg` fechava com erro ao trocar de Aero Claro para Aero Dark**
  (page fault): os dois são o mesmo arquivo de tema, e a cor do tema
  atual não existia na lista do outro, deixando a cor sem seleção.
- **De Aero Dark para Aero Claro** o `winecfg` mantinha a cor escura ou
  desligava o Aero. Agora seleciona a cor clara e o modo Claro.

## [1.0-build-014] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **Aero Dark escuro de verdade:** barras de rolagem, botões, abas,
  caixas de seleção, listas suspensas e barra de status usavam as
  imagens claras do Aero. Agora o tema tem imagens próprias
  (`black_*.bmp`), geradas das claras por
  `dlls/aero.msstyles/make_black.py`, e cores de texto e fundo
  compatíveis. O Aero Claro não muda.
- **Garrafas existentes recebem o tema novo:** com o Aero ativo, o Wine
  não conseguia trocar o arquivo do tema numa atualização. O
  `winebottle` agora faz a troca antes de abrir qualquer programa.
- **Texto preto em abas e páginas de diálogo** com tema ativo: agora
  segue as cores do sistema.
- **Fundo da lista do WinRAR** ficava escuro ao trocar para um tema
  claro quando o programa tinha sido aberto em um tema escuro.
- **Restos da lista na barra de status** ao redimensionar a janela
  (visível no WinRAR, com qualquer tema): o fundo agora é apagado.

## [1.0-build-013] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Alterado

- **Lápis no lugar do quadrado:** o ícone de temas agora é um lápis
  fino de 20×20, desenhado em GDI com bordas suaves, sem caixa nem
  borda, nas cores do tema atual e um pouco mais forte sob o mouse.
  Continua um por janela, no canto superior direito da área cliente;
  clique abre a paleta e clique direito encerra.

### Corrigido

- **O tema muda a janela inteira, sem reabrir o app.** Eram várias
  causas independentes:
  - `win32u`: as brushes e pens de cor de sistema ficavam com a cor
    antiga (só o texto mudava) e, ao serem atualizadas, tinham o
    handle destruído. Agora mudam de cor mantendo o mesmo handle. O
    registro só é relido após `WM_SYSCOLORCHANGE`, e não mais a cada
    `GetSysColor` como na build 012.
  - `uxtheme`: cada processo lia o tema só ao iniciar; agora os apps
    abertos recarregam o tema aplicado por outro processo. O `user32`
    mantém a DLL carregada mesmo sem tema ativo.
  - `comctl32`: os controles atualizam as cores em cache também em
    `WM_THEMECHANGED`; listas, calendário e dicas deixam de guardar a
    cor de fundo da criação.
  - Picker e `winecfg` avisam todas as janelas e controles e enviam
    `ImmersiveColorSet`, que faz o WinRAR sair do modo escuro próprio.
- **Aero pelo picker:** `ApplyTheme` e `OpenThemeFile` só existem por
  ordinal, mas eram procuradas por nome. Ao contrário do que diz a
  build 010, nunca chegavam a ser chamadas.
- **Paleta que não reabria:** sem gerenciador de janelas, ativar o app
  o deixava por cima do ícone, que parava de receber cliques.
- **Endereço do WinRAR cortado** após a troca de tema: o campo de texto
  rolava até o fim enquanto ainda tinha 1 pixel de largura.

### Limitações conhecidas

- O **Aero Dark** ainda usa as imagens claras do Aero em botões, abas,
  barras de rolagem e de status, também em apps recém-abertos.

## [1.0-build-012] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **Tema muda sem fechar o app:** a causa era o cache por processo
  de cores de sistema no `win32u` (`get_rgb_entry` lia o registro
  só na primeira vez e nunca mais). O picker escrevia a nova paleta
  no registro e chamava `SetSysColors`, mas isso só atualizava o
  próprio processo — os apps abertos continuavam lendo a cor antiga
  em cache no próximo `WM_PAINT`. `get_rgb_entry` agora relê o
  registro a cada acesso e invalida a brush/pen cacheada quando o
  valor muda. Verificado no Xvfb com uma janela instrumentada que
  registra cada paint: Preto → Claro → Preto, com o pixel mudando
  de `22 22 24` para `255 255 255` e de volta, sem reiniciar.

## [1.0-build-011] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Alterado

- **Ícone de temas dentro da janela:** o botão flutuante no canto da
  tela foi substituído por um ícone pequeno e discreto (28×28) no
  canto superior direito da área de cada aplicativo aberto. Cada
  janela tem o seu, e o ícone acompanha a janela ao mover ou
  redimensionar (atualização a cada 150 ms). Um clique abre a
  paleta de temas; clicar num tema aplica-o na hora. Verificado no
  Xvfb: Notepad e regedit abertos ao mesmo tempo, cada um com seu
  ícone, e o ícone segue o Notepad após `SetWindowPos`.

## [1.0-build-010] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Alterado

- **Botão de temas mais visível:** o `wine-theme-picker.exe` passou
  de 40×40 para 48×48, com borda dourada de 2px e pontos maiores,
  para não se perder no canto superior direito da tela.
- **Troca de tema sem reiniciar:** ao escolher um tema, o picker agora
  chama `ApplyTheme` de verdade (broadcast de `WM_THEMECHANGED`),
  reafirma a paleta com `SetSysColors`, envia `WM_SYSCOLORCHANGE` e
  força o repaint de cada janela aberta (`InvalidateRect` +
  `UpdateWindow`). Janelas novas e controles clássicos atualizam na
  hora; apps que cacheiam a paleta na inicialização (ex.: WinRAR)
  podem precisar de uma interação ou de reiniciar — limitação do
  flush de pintura do Wine/X11, não do registro (verificado no Xvfb:
  `GetSysColor` já retorna a cor nova imediatamente).

## [1.0-build-009] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Adicionado

- **Botão flutuante de temas (`wine-theme-picker.exe`):** ícone
  discreto no canto superior direito da tela, sempre visível sobre
  os aplicativos. Um clique abre a paleta com os 11 temas (Aero
  Claro, Aero Dark, Claro, Sépia, Escuro (Cinza), Preto, Azul /
  Verde / Roxo Noturno e Sem tema Dark/Light); clicar num tema
  aplica a paleta na hora, igual ao winecfg, com destaque dourado
  no tema ativo. O `winebottle run` inicia o botão junto com o
  programa (uma instância por garrafa) e há o comando
  `winebottle theme-picker [NAME]` para iniciar manualmente;
  clique direito no botão encerra. Verificado no Xvfb na garrafa
  `teste`: botão em `1552,8`, paleta completa e Azul Noturno
  aplicado (`Menu 26 38 60`, `Window 32 46 70`).

## [1.0-build-008] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **Sem tema + WinRT invertia as cores no winecfg:** com *Sem tema* e
  WinRT em **Dark** a tela ficava branca, e com **Light** ficava
  escura. A causa era a ordem do `PSN_APPLY`: `apply_sysparams()`
  rodava depois de `apply_theme()` e repunha as cores lidas antes da
  troca (um passo de atraso). Agora `apply_sysparams()` roda antes e
  `apply_theme()` tem a palavra final. Verificado no Xvfb na garrafa
  `teste`: Dark dá `Menu 39 39 39`/`Window 45 45 48` e Light dá
  `Menu 212 208 200`/`Window 255 255 255`, em `Control Panel\Colors`
  e no backup do ThemeManager.

### Adicionado

- **Aero renomeado e temas de paleta no winecfg:** o *Aero* virou
  **Aero Claro** (nome de exibição do `aero.msstyles`) e o *Aero
  Black* virou **Aero Dark**, logo abaixo dele. Abaixo dos Aero,
  novos temas só de paleta de cores de sistema (sem `.msstyles`,
  tema desativado): **Claro**, **Sépia**, **Escuro (Cinza)**,
  **Preto**, **Azul Noturno**, **Verde Noturno** e **Roxo
  Noturno**. O `winebottle` ganhou o alias `theme aero-dark` para
  o `aero-black`. Verificado no Xvfb: lista completa, Azul Noturno
  e Aero Dark aplicam as paletas certas.

## [1.0-build-007] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Adicionado

- **Tema Aero Black:** nova opção **Aero Black** na lista de temas do
  winecfg (*Configuração do Wine → Integração com Área de Trabalho →
  Tema*). O `aero.msstyles` ganhou a cor **Black** (segundo ini,
  `BLACK_INI`), que reaproveita os bitmaps do Aero mas pinta as cores
  de sistema em cinza-escuro (menu `39 39 39`, janela `45 45 48`,
  destaque `65 65 65`, texto claro) e mantém o tema Aero ativo
  (`ThemeActive=1`, `ColorName=Black`). Equivalente em linha de comando:
  `winebottle set <garrafa> theme aero-black`. Verificado no Xvfb na
  garrafa `teste`: a entrada aparece na lista, e ao aplicar ficam
  `ThemeActive=1`, `ColorName=Black` e a paleta escura em
  `Control Panel\Colors` e no backup do ThemeManager.

## [1.0-build-006] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **Tema WinRT no winecfg voltava misturado (branco/preto):** ao mudar
  Light/Dark em *Configuração do Wine → Integração com Área de
  Trabalho*, só as flags `AppsUseLightTheme`/`SystemUsesLightTheme`
  eram gravadas, e o `ApplyTheme` restaurava a paleta clara salva como
  backup "unthemed" — controles clássicos ficavam brancos e programas
  sensíveis ao tema iam para o escuro. Agora o winecfg reimpõe, ao
  aplicar, a paleta correspondente (escura cinza com Aero desativado,
  ou clara com Aero) tanto em `Control Panel\Colors` quanto no backup
  do ThemeManager; `winebottle set theme` grava a mesma paleta nos
  dois lugares. Verificado no Xvfb nas garrafas `teste` nos dois
  sentidos (Dark→Light→Dark).

## [1.0-build-005] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- **Menus do WinRAR (e de outros programas que pintam seus próprios
  menus):** a barra de menus e os menus suspensos usavam cinzas
  diferentes — a barra tomava o cinza do sistema (`53,53,56`) e o
  dropdown o cinza próprio do WinRAR (`39,39,39`, destaque `65,65,65`).
  As cores de menu do tema escuro (`Menu`/`MenuBar` e
  `Hilight`/`MenuHilight`/`HotTrackingColor`) foram alinhadas a esses
  cinzas, de modo que as áreas nativas combinam com os menus próprios
  do programa. Verificado no Xvfb na garrafa `teste`.

## [1.0-build-004] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Alterado

- **Tema cinza-escuro dos programas do Windows:** as garrafas novas e as
  predefinições passam a usar um tema escuro em tons de cinza (superfícies
  `#2d2d30`/`#353738`, texto claro) em vez de branco. Implementado pelas
  cores de sistema do registro (`Control Panel\Colors`) e pelo sinalizador
  `AppsUseLightTheme=0`, com o tema Aero desativado — ele sobrescreveria
  as cores ao carregar. Nova configuração `theme` (`dark`/`light`) na
  linha de comando e interruptor **Tema escuro (cinza)** no aplicativo.
  Programas que pintam o próprio fundo não são afetados.

## [1.0-build-003] - 2026-12-27

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Alterado

- **Tema preto elegante:** o aplicativo Wine 1.0 Garrafas passa a usar
  sempre o esquema escuro, com superfícies quase pretas e acento dourado
  champanhe; emblemas das predefinições e o ícone do aplicativo foram
  redesenhados na mesma paleta.
- **Desempenho por padrão:** renderizador Vulkan nas predefinições Padrão
  e Jogos (antes o padrão caía para OpenGL); fluxo de comandos
  multithread (CSMT) e logs do vkd3d silenciados automaticamente, com a
  nova configuração `perf` (`on`/`off`) na linha de comando e interruptor
  **Desempenho** no aplicativo; o pacote carrega o módulo `ntsync` na
  instalação e a cada inicialização.

## [1.0-build-002] - 2026-12-18

Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Corrigido

- Atalhos que os instaladores criam no menu de aplicativos (por exemplo o do
  WinRAR) não abriam nada: o Wine os gravava como `Exec=... wine ...`, mas este
  Wine fica em `/opt/wine-1.0` e não há `wine` no PATH. O `winemenubuilder`
  agora grava o caminho absoluto do Wine em execução, tanto nos atalhos quanto
  nas associações de arquivo (`.rar`, `.chm`, `.reg`...).
- Atalhos já existentes no formato antigo são corrigidos automaticamente pelo
  novo comando `winebottle repair-menus`, que roda quando um programa iniciado
  pelo `winebottle` termina (como um instalador) e quando o aplicativo abre.
  Só altera atalhos das garrafas do `winebottle`; os de outros prefixos ficam
  intactos.

### Alterado

- O número do build passa a avançar a cada compilação, no nome do pacote, no
  backup e neste arquivo.

## [1.0-build-001] - 2026-12-18

Primeira versão. Baseada no Wine **12.0-rc2** (commit `2ec53b8025b`).

### Adicionado

- **`winebottle`**, gerenciador de garrafas (`tools/bottles/winebottle`):
  - criar, listar, inspecionar, apagar e definir a garrafa padrão;
  - executar `.exe`, `.msi`, `.bat` e `.lnk` numa garrafa;
  - predefinições `default`, `gaming`, `office` e `legacy`;
  - configurações por garrafa: versão do Windows, renderizador Direct3D
    (Vulkan/OpenGL/GDI), área de trabalho virtual, DPI, suavização de fontes,
    substituição de DLLs, canais de depuração e variáveis de ambiente;
  - atalhos no menu de aplicativos do desktop;
  - backup e restauração de garrafas em `.tar.gz`;
  - `doctor`: verifica Vulkan, OpenGL, áudio, GStreamer, WoW64, ntsync,
    sessão gráfica e espaço em disco;
  - `shell`: terminal com o ambiente da garrafa, para usar o winetricks e
    outras ferramentas.
- **Wine 1.0 Garrafas** (`tools/bottles/winebottle-gui`), aplicativo GTK 4 /
  libadwaita:
  - layout em duas colunas que se adapta a telas estreitas, tema claro e escuro;
  - cor de destaque vinho e emblemas coloridos por predefinição;
  - página da garrafa com botão de execução, grade de programas instalados
    (com o ícone real extraído pelo Wine), compatibilidade, ferramentas,
    opções avançadas e gerenciamento;
  - arrastar e soltar `.exe`/`.msi` na janela para executar;
  - diálogo de nova garrafa com cartões de finalidade;
  - verificação do sistema, backup, restauração e confirmação antes de apagar;
  - atalhos Ctrl+N (nova garrafa), Ctrl+O (executar) e Ctrl+Q (sair).
- `winebottle doctor --porcelain`: saída legível por máquina, usada pelo aplicativo.
- Ícone do aplicativo (`org.winebottle.Manager`).
- Entradas de desktop: **Wine 1.0 Garrafas** e a associação de arquivos
  `.exe`, `.msi` e `.lnk` com a garrafa padrão.
- `tools/bottles/build-deb.sh`, que gera o pacote `wine.1.0-build-001_amd64.deb`.
- `README.md` e `CHANGELOG.md` em português.

### Corrigido (atualização do build 001)

- A lista de programas do aplicativo agora se atualiza sozinha ao instalar ou
  desinstalar, sem fechar e reabrir: ela acompanha o Menu Iniciar da garrafa,
  a Área de Trabalho e os atalhos e ícones criados pelo Wine, e também é relida
  quando um instalador, desinstalador ou ferramenta (como o Painel de controle)
  termina e quando a janela volta ao foco. A verificação compara datas de
  modificação das pastas em vez de usar inotify, que falha em silêncio quando o
  limite de monitores do sistema está esgotado.
- Fontes pequenas e diferentes das do sistema nos programas do Windows:
  - nova configuração `fonts` (`system`/`wine`) e o interruptor
    **Fontes do sistema** no aplicativo;
  - usa a fonte da interface do GNOME nos diálogos (MS Shell Dlg), Segoe UI,
    Tahoma, Microsoft Sans Serif e nas fontes de menu, título, mensagem e status;
  - calcula o DPI para o texto de 8 pt dos diálogos ter o tamanho do texto do
    sistema (Inter 10,5 pt → 126 DPI);
  - segue a suavização do sistema e faz os programas desenharem nessa escala em
    vez de serem esticados (`HIGHDPIAWARE`);
  - ligado por padrão nas predefinições Padrão, Jogos e Escritório;
  - `fonts wine` restaura exatamente os valores de um prefixo novo do Wine.
- `winebottle doctor` acusava falsamente a falta de Vulkan, GStreamer e
  PulseAudio (`grep -q` com `pipefail`), e o aplicativo omitia a última verificação.
- Pacote e garrafas 4× menores: as DLLs do Windows são instaladas sem símbolos
  de depuração (pacote de 279 MiB para 93 MiB; garrafa nova de 2,0 GB para 895 MB).

### Compilação

- Compilação **WoW64** (`--enable-archs=i386,x86_64`) com mingw-w64:
  programas de 32 e 64 bits rodam sem bibliotecas multiarch i386.
- Ativados: Vulkan, OpenGL/EGL, X11, Wayland, PulseAudio, GStreamer, FFmpeg,
  VA-API, OpenCL, SDL2, libusb, CUPS, SANE, gPhoto2, PC/SC, Kerberos, D-Bus, udev.
- Instalado em `/opt/wine-1.0`, com comandos de sufixo `-1.0` em `/usr/bin`,
  para não conflitar com o pacote `wine` da distribuição.

### Alterado

- O `README.md` original do Wine foi movido para `documentation/README.upstream.md`.

### Limitações conhecidas

- Não há suporte a ISDN (libcapi20), Samba NetAPI nem OSS v4.
- Jogos com anti-cheat em modo kernel e programas que instalam drivers não funcionam.
- O DXVK/VKD3D-Proton não está incluído; veja o README para instalar.
