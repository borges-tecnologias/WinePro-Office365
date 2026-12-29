# Arquitetura

Como esta distribuição é montada, o que ela altera no Wine 12.0-rc2 e por quê.
O histórico por versão está no `CHANGELOG.md`.

## Visão geral

```
 Wine 1.0 Garrafas (winebottle-gui, GTK 4)
            │ chama
            ▼
 winebottle (Bash) ── lê e grava ──► ~/.local/share/winebottles/NOME/
            │                          ├─ bottle.conf   configurações
            │ WINEPREFIX, WINEDEBUG…   └─ prefix/       prefixo do Wine
            ▼
 /opt/wine-1.0/bin/wine  ── inicia ──► programa do Windows
            │                          wine-theme-picker.exe (temas e escala)
            ▼
 DLLs do Wine (dlls/) ─► win32u + drivers ─► X11/Wayland, OpenGL/Vulkan
```

- O **`winebottle` é a única fonte de verdade**. A interface gráfica não guarda estado.
- O pacote vive em `/opt/wine-1.0` e só cria comandos com sufixo (`wine-1.0`,
  `winecfg-1.0`…), então convive com o Wine da distribuição.
- A compilação é **WoW64**: 64 e 32 bits no mesmo prefixo, sem bibliotecas de 32 bits no
  Linux.

## Pastas

| Caminho | Conteúdo |
|---|---|
| `wine/` | código-fonte; repositório Git |
| `wine/tools/bottles/` | tudo o que não é do Wine original: garrafas, interface, seletor, pacote |
| `wine/dist/` | pacotes `.deb` gerados, fora do Git; publicados em *Releases* |
| `wine/.claude/skills/` | roteiro para agentes |
| `build/` | árvore compilada, fora do Git; pode ser refeita |

### `tools/bottles/`

| Arquivo | Papel |
|---|---|
| `winebottle` | cria, configura e executa garrafas; `set_theme()`, `apply_preset()`, `bottle_env()`, `cmd_doctor()` |
| `winebottle-gui` | aplicativo GTK 4 / libadwaita (Python); `published_version()` lê a última Release e `install_release()` baixa, confere e chama `pkexec winebottle install-update` |
| `test-update.py` | testa a atualização, sem rede nem root |
| `wine-theme-picker.c` | botão de três pontinhos em cada janela, com os temas e a escala; o `winex11` o prende à janela do programa (`X11DRV_DOCK_OVERLAY`); imprime o DPI novo, que o `winebottle` grava no `bottle.conf`; compilado pelo `build-deb.sh` |
| `build-deb.sh` | instala numa pasta temporária, remove símbolos e gera o `.deb` |
| `ntsync.conf` | carrega o módulo `ntsync` na inicialização |

## Alterações no Wine

### Temas

O Wine não tem modo escuro para os controles clássicos. O tema `dark` desliga o Aero e
grava uma paleta cinza em `Control Panel\Colors`, com cópia no `ThemeManager`, que o
`uxtheme` restaura ao desativar um tema. O Aero Dark mantém o Aero, com imagens próprias.

| Parte | Alteração |
|---|---|
| `win32u` | cores de sistema relidas após `WM_SYSCOLORCHANGE`; brushes e pens mudam de cor sem trocar o handle |
| `uxtheme` | programas abertos recarregam o tema aplicado por outro processo |
| `user32` | mantém o `uxtheme` carregado; campo de texto não rola antes de ter tamanho |
| `comctl32`, `comctl32_v6` | controles atualizam as cores guardadas em `WM_THEMECHANGED` |
| `aero.msstyles` | cor `Black` (Aero Dark) e imagens `black_*.bmp`, geradas por `make_black.py` |
| `programs/winecfg` | 11 temas na página de aparência |
| `winex11.drv` | `dock_overlay_window()` põe o botão de temas na barra de título do gerenciador de janelas (`get_title_bar()`) ou, sem ela, dentro da janela X do programa, com gravidade no canto; `get_subwindow_mode()` impede o programa de desenhar sobre ele |

### Microsoft 365 / Office

| Parte | Alteração | Sem ela |
|---|---|---|
| `wintrust` | não escreve em memória já liberada | o serviço de instalação cai (erro 0-2035) |
| `msxml3`, `libs/xml2` | esquemas UTF-16 e circulares, `\uXXXX`, XPath com prefixo e números negativos | erro 30175-45; parada em "Atualizando" |
| `sppc`, `slc` | guardam, listam e removem licenças; **não ativam nada** | erro 30015-11 |
| `appxdeploymentclient` | `IPackageManager6`, só "não implementado" | instalação incompleta |
| `combase` | `CoRegisterActivationFilter` | falha ao abrir documentos |
| `virtdisk` | não anuncia um disco virtual sem dados | Word fecha ao abrir documento |
| `vcruntime140`, `kernel32`, `kernelbase` | funções que faltavam | módulos do Office não carregam |
| `user32` | `CalculatePopupWindowPosition`, `InheritWindowMonitor` | exceção `0xc06d007f` |
| `jscript` | objeto `Intl` (`intl.c`) | login de conta pessoal em branco |
| `windows.web` | `HttpClient` e `HttpBaseProtocolFilter` (`http.c`) | Word fecha após 1 minuto conectado |
| `d2d1` | `CreateSharedBitmap` herda as opções do bitmap de origem | grade do Excel preta |
| `d2d1` | `D2D1_UNIT_MODE_PIXELS` ignora o DPI (`d2d_device_context_get_scale()`) | blocos pretos no Excel fora de 100% |
| `dxgi` | `Present1` com `DirtyRects` completa o quadro com o anterior | faixa e página do Word pretas |
| `urlmon` | libera o filtro MIME ao soltar o fluxo | arquivo preso; atualização falha com 30015 |
| `rstrtmgr` | Restart Manager: lista e fecha programas; só reinicia serviços | atualização falha com 30147-26 se houver Office aberto |
| `ntdll` | `RtlValidRelativeSecurityDescriptor` com a lógica certa | registro virtual do Office vazio; idioma não instala |
| `server`, `services`, `wtsapi32` | serviços na sessão 0; estação de janelas buscada na sessão do processo | pedido "Salve o seu trabalho" invisível |
| `comctl32_v6`, `win32u` | `SysLink` respeita a cor do programa; caracteres de direção não aparecem | mensagens do instalador ilegíveis |

### Escala ao vivo

Quem muda `LogPixels` envia `WM_SETTINGCHANGE` à janela da área de trabalho (`explorer`).
Ela chama `update_monitors_dpi()` (`win32u/sysparams.c`), e o servidor troca o DPI de
todas as janelas de uma vez (`update_desktop_monitor_dpi()`). Cada janela recebe
`WM_WINE_DPICHANGED`: as que acompanham o monitor ganham `WM_DPICHANGED`; as outras são
ampliadas. Só gravar o registro não basta: `wine-theme-picker.exe apply-dpi` envia o aviso.

### Firefox

| Parte | Alteração |
|---|---|
| `d3d11` | `IDXGIKeyedMutex` em `d3d_texture2d`, só com `D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX` |
| `userenv`, `kernelbase` | identificador de "app container"; o registro dele não é implementado |
| `dwrite` | `get_fontface_table()` protegida contra uso simultâneo |

### Padrões do registro (`loader/wine.inf.in`)

Valem para toda garrafa nova, e para as antigas após `wineboot -u`.

| Valor | Motivo | Quando rever |
|---|---|---|
| Office `DisableHardwareAcceleration=1` | com aceleração, o Office usa texturas compartilhadas entre dispositivos | quando `GetSharedHandle` funcionar no `dxgi` |
| Office `DisableOneAuth=1` | o login novo exige o gerenciador de contas do Windows | se o Wine passar a ter um, ou se o Office ignorar o valor |
| `riched20=native,builtin` | programas que trazem a própria versão dependem dela | – |

A Microsoft [não recomenda](https://learn.microsoft.com/microsoft-365/troubleshoot/administration/disabling-adal-wam-not-recommended)
desligar a autenticação nova. Uma atualização do Office pode exigir outra solução.

## Limites conhecidos no código

- `windows.web`: as classes HTTP existem, mas toda requisição devolve `E_NOTIMPL`. Os
  painéis do Office em React Native ficam sem rede.
- `jscript`: `Intl` ignora o idioma e as opções pedidas; usa o idioma do usuário.
- `dxgi`: os parâmetros de rolagem do `Present1` são ignorados.
- `InheritWindowMonitor` e `FindPackagesByPackageFamily` são só esqueletos.

Os atalhos deliberados estão marcados no código com `shortcut:`.

## Próximos passos possíveis

1. Excel fora de 100%: nome da planilha que não aparece na aba. O texto chega branco à
   `d2d1` também em 100%, onde aparece escuro; falta achar quem desenha o texto escuro.
2. Word: F12 mostra as teclas de atalho em vez de abrir o "Salvar como".
3. Texturas compartilhadas entre dispositivos (`dxgi`/`wined3d`), para ligar a aceleração.
4. Requisições reais em `windows.web`.
5. Conferir o Office numa placa de vídeo real: as verificações até a 022 foram em tela
   virtual.
