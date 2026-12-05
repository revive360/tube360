<a href="https://github.com/revive360/catalog/blob/main/generated/apps/tube360.md"><img align="right" width="128" src="https://raw.githubusercontent.com/revive360/catalog/main/generated/badges/tube360-medal.svg" alt="Medalha Revive360 Project"></a>

# YouTube no Xbox 360, sem PC.

<p align="center">
  <img src="docs/img/hero.jpg" alt="Tube360 rodando no Xbox 360: grade de vídeos no estilo do YouTube" width="100%">
</p>

<p align="center">
  <a href="https://github.com/revive360/catalog/blob/main/generated/apps/tube360.md"><img src="https://raw.githubusercontent.com/revive360/catalog/main/generated/badges/tube360.svg" alt="Revive360 Official" height="28"></a><br>
  <a href="https://github.com/revive360/tube360/releases/latest"><img src="docs/img/badges/release.svg" alt="Release v0.4.1"></a>
  <img src="docs/img/badges/xbox360.svg" alt="Xbox 360">
  <img src="docs/img/badges/console-first.svg" alt="Console-first H.264">
  <a href="LICENSE"><img src="docs/img/badges/license-pt.svg" alt="MIT"></a>
</p>

<p align="center">
  <a href="README.md">English</a> · <b>Português</b>
</p>

> [!TIP]
> **O Tube360 é grátis e tem licença MIT.** Se ele ressuscitou o seu console, **deixa uma ⭐ no repositório**. É a única coisa que eu peço, e é assim que outras pessoas acham o projeto.

O **Tube360** é um cliente nativo do YouTube para Xbox 360. Abra o `.xex` pelo Aurora, FSD ou XeXMenu e assista ao YouTube **direto no console, sem PC**. Conta, histórico, inscrições, biblioteca, Música, player de Shorts, transmissão pelo celular e som no Google Nest também rodam no Xbox, e o celular pode virar controle remoto. A v0.3.2 é a última versão com servidor auxiliar.

Um projeto da [Revive360](https://github.com/revive360): homebrew open source para o Xbox 360.

Sem TV stick, sem smart TV, sem navegador. Só o Xbox 360 que você já tem.

---


> **Privacidade:** relatórios automáticos de falhas vêm ligados. Depois de um travamento ou de uma abertura que falhou, na próxima abertura o launcher envia versão, modelo/placa, tela, erro e até 300 linhas de log limpas para `tube360.hypermind.space`. IPs, IDs de vídeo, nomes Cast e tokens são removidos antes do envio. Desligue em **Configurações → Relatórios de erro** ou crie `no-error-reports.txt` junto de `default.xex`. [Dados, retenção e código da limpeza](docs/PRIVACY.md).

## Novidades da 0.4.1

A maior atualização até agora: quase todas as telas mudaram.

- **YouTube Music reconstruído**: Início com Ouvir de novo, seleções rápidas, mixes e chips de clima; Explorar com lançamentos, paradas e climas e gêneros; Biblioteca com músicas, álbuns e artistas; busca com os filtros do próprio YouTube Music e o resultado principal ([#36](https://github.com/revive360/tube360/issues/36), [#37](https://github.com/revive360/tube360/issues/37), [#38](https://github.com/revive360/tube360/issues/38), [#39](https://github.com/revive360/tube360/issues/39))
- **Tocando agora como no YouTube Music**: anterior, barra de tempo, curtir e não curtir, repetir e aleatório, um botão Música ↔ Vídeo que fica dentro do Music e uma fila que você rola e pula ([#16](https://github.com/revive360/tube360/issues/16), [#17](https://github.com/revive360/tube360/issues/17), [#18](https://github.com/revive360/tube360/issues/18), [#19](https://github.com/revive360/tube360/issues/19), [#20](https://github.com/revive360/tube360/issues/20))
- **Player de Shorts**: vertical, cima e baixo passam para o próximo Short, com curtir, não curtir, comentários e o canal ([#23](https://github.com/revive360/tube360/issues/23))
- **Fileiras na tela do vídeo**: aperte para baixo e veja Próximos, Do canal e Relacionados ([#24](https://github.com/revive360/tube360/issues/24))
- **Canais**: cabeçalho com `@handle`, inscritos, número de vídeos, descrição e selo de verificado; abas Início, Vídeos, Shorts, Ao vivo e Playlists; Mais recentes, Em alta ou Mais antigos ([#26](https://github.com/revive360/tube360/issues/26), [#33](https://github.com/revive360/tube360/issues/33))
- **Início**: uma aba Ao vivo com as lives das suas inscrições ([#4](https://github.com/revive360/tube360/issues/4)), os chips e as fileiras do próprio YouTube quando você está logado ([#35](https://github.com/revive360/tube360/issues/35)), visualizações, data e duração nos cartões ([#5](https://github.com/revive360/tube360/issues/5), [#8](https://github.com/revive360/tube360/issues/8)) e uma linha de exclusivo para membros no verde do YouTube ([#14](https://github.com/revive360/tube360/issues/14))
- **Busca**: canais nos resultados, com avatar, e data e descrição nos vídeos, além dos filtros Shorts e Canais ([#34](https://github.com/revive360/tube360/issues/34))
- **Celular como controle**: abra uma página no mesmo Wi-Fi, digite o código que aparece na TV e pesquise, pause e ajuste o volume. Sem app no celular ([#46](https://github.com/revive360/tube360/issues/46))
- **Tamanho do texto**: Normal, Grande e Maior nas Configurações, com um piso maior para o texto na tela de 720
- **Seus vídeos**: um quarto atalho da Biblioteca abre os envios da conta conectada ([#6](https://github.com/revive360/tube360/issues/6))
- **Configurações em seções**, com o volume do vídeo num painel de som ([#30](https://github.com/revive360/tube360/issues/30), [#9](https://github.com/revive360/tube360/issues/9))
- **Confirmação ao sair**: o ícone de desligar pergunta "Sair do Tube360?" antes de fechar

**Corrigido a partir dos relatos de vocês:** o travamento em SD/480p que liderava os relatórios automáticos ([#79](https://github.com/revive360/tube360/issues/79)); vídeos e lives exclusivos para membros agora tocam para membros ([#11](https://github.com/revive360/tube360/issues/11)); miniaturas em HD ([#15](https://github.com/revive360/tube360/issues/15)); descida mais suave de 1080p para 720p ([#45](https://github.com/revive360/tube360/issues/45)); erros que dizem o motivo, e o A tenta de novo; Biblioteca mais rápida ([#28](https://github.com/revive360/tube360/issues/28)); um único mapa de botões em todas as telas; o travamento do adaptador HDMI→VGA ([#7](https://github.com/revive360/tube360/issues/7)).

### Atualizando

Da 0.3.2 ou 0.3.3: Configurações → Atualizações do app, aperte A e abra o app de novo. A atualização troca o app; o ZIP/7z completo traz também o novo lançador.

Da 0.3.0 ou 0.3.1: copie a pasta `Tube360` nova inteira por cima da antiga **uma vez**. A conta e as configurações continuam. Daí em diante, as atualizações vêm de Configurações → Atualizações do app.

O resto está no [CHANGELOG](CHANGELOG.md).

## Testado em, e o que ainda não foi testado

Tudo foi testado no Xbox 360 E do autor (placa Corona) com BadUpdate. Eu não tenho os outros modelos, então a tabela também conta o que os usuários confirmaram:

| Console | Situação |
|---|---|
| 360 E e Slim (Corona, Winchester) | Testado num 360 E. Usa o modo de vídeo nativo |
| Slim S (Trinity) | Confirmado por um usuário (RGH). Usa o modo de vídeo mais seguro |
| Fat (Xenon, Zephyr, Falcon, Jasper) | Jasper confirmado por um usuário (BadUpdate, TV de tubo em 480i). Xenon, Zephyr e Falcon ainda sem confirmação. Usa o modo de vídeo mais seguro |
| RGH, JTAG, ABadAvatar | RGH confirmado por um usuário num Slim Trinity, ABadAvatar por um usuário num Corona. JTAG ainda não confirmado |
| TV de tubo em 480i | Confirmado por um usuário num Fat Jasper. Escolha Preencher (cortar) nas Configurações para tirar a moldura preta dos vídeos 4:3 |
| Adaptador HDMI→VGA em 720p | Travamento logo depois do logo do Vulkan corrigido na 0.4.1 ([#7](https://github.com/revive360/tube360/issues/7)), esperando um usuário confirmar em hardware real. Com o painel na resolução do próprio monitor ele abre, em 640x480 |

`video-driver.txt` aceita `auto`, `safe` ou `native` se você quiser forçar um modo. [Detecção de placa e simulação](docs/BOARD-SIMULATION.md)

### Deu problema? Mande os logs

1. Logo depois do travamento, **antes de abrir o app de novo**, abra a pasta `Tube360` por FTP. Alguns logs são sobrescritos a cada abertura.
2. Pegue o `startup.log`, o `launcher.log` e todos os `boot-*.log`.
3. Abra uma [issue](https://github.com/revive360/tube360/issues) com eles, o modelo do console, o desbloqueio (BadUpdate, RGH, JTAG ou ABadAvatar) e a saída de vídeo (HDMI, componente ou VGA, e 480/720/1080). Uma foto da tela de erro também ajuda.

> [!WARNING]
> Nunca mande o `yt-console-account.json` nem nenhum arquivo de conta, cookie ou pareamento. Os logs têm caminhos locais e o relógio do console, então confira antes de postar. [Como ler os logs de abertura](docs/STARTUP-DIAGNOSTICS.md)

## Destaques

| | |
|---|---|
| 🎮 **100% no Xbox, sem Xbox Live** | Instale, navegue e assista no próprio console. Sem PC ligado e sem assinatura ou login no Xbox Live. |
| 👤 **Sua conta na TV** | Login por código, recomendações, inscrições, histórico e retomada, Assistir mais tarde, playlists, gostei e não gostei. O token fica no console. |
| 🎞️ **Imagem e faixa de áudio** | Perfis Automático, 720p60 e 1080p30; saída 480/720p/1080p; faixa original por padrão e dublagens oferecidas pelo vídeo no player. Resolução e cadência se adaptam à fonte, à rede e à carga do console. |
| 🔴 **Legendas e lives** | Legendas em VOD, busca de posição, botão para voltar ao vivo e próximo automático. Legendas ao vivo ainda não são suportadas. |
| 🔊 **Google Nest / caixa Google Cast** | O console manda a URL da faixa do YouTube à caixa e segue o relógio dela. Sem PC ou pareamento Bluetooth. Lives diretas usam som na TV por enquanto. |
| 📱 **App oficial do YouTube no celular** | Pareamento por código de TV ou descoberta na rede. Play, pausa, busca de posição, volume e filas usam o receptor nativo do Xbox. |
| ⏭️ **SponsorBlock** | Pule patrocínios, autopromoção e lembretes de inscrição com um botão ou automaticamente. Os trechos vêm da comunidade do SponsorBlock e podem errar. |
| 🕒 **Assistir mais tarde sem conta** | Salve vídeos e continue de onde parou, guardado no console. |
| 💬 **Comentários e não gostei** | Leia e role comentários sem sair do vídeo. Contagem de não gostei estimada pelo Return YouTube Dislike, identificada como estimativa. |
| ⏩ **0,25×–2× e repetir** | Oito velocidades com preservação do tom da voz; Repetir vídeo no player. Velocidade diferente de 1× usa som na TV; o timer tem prioridade sobre a repetição. |
| 📺 **TV de tubo e tamanho do texto** | Saída 480 em 4:3, área segura e Tamanho do texto (Normal, Grande, Maior). Ajustar com faixas ou preencher com recorte; o tamanho do texto também vale em HD. 480i/480p segue o painel do Xbox. |
| 🔐 **Atualização automática assinada** | Regras verificadas por Ed25519 ao abrir e periodicamente na Home, com reserva automática. Quando o YouTube muda algo, um arquivo de regras assinado conserta todos os consoles sem versão nova. |
| 🌙 **Timer de dormir** | De 15 minutos a 2 horas, ou fim do vídeo, com aviso 60 s antes (A soma 15 min, B cancela) e o volume baixando. Depois o console se desliga sozinho. |
| 🏷️ **Selo de membros** | Identifica vídeos exclusivos do canal na navegação. Vídeos e lives exclusivos tocam para membros pela conta da TV; o selo não libera conteúdo pago. |
| 🎵 **Música** | O YouTube Music reconstruído: Início com climas e mixes, Explorar, Biblioteca, Tocando agora com barra de tempo, curtir, repetir e aleatório, Música ↔ Vídeo e busca com filtros. Alternativa pelo cliente de TV quando o Music web recusa a conta; navegação pública continua disponível. [Detalhes e limites](docs/MUSIC-ACCOUNT.md). |
| 🎬 **Player de Shorts** | Player vertical com cima e baixo para o próximo Short, curtir, não curtir, comentários e o canal. |
| 📱 **Celular como controle** | Uma página no seu Wi-Fi local: pareie com o código que aparece na TV e pesquise, pause e ajuste o volume. Sem app no celular. |
| 🧭 **Canais e biblioteca** | Vídeos, lives e playlists do canal, inscrição, avatares redondos e capas da biblioteca. |
| 📡 **Rede fraca** | Retoma conexões interrompidas e troca para uma qualidade mais leve quando necessário. |
| ⚡ **YouTube direto no Xbox** | HTTPS com o YouTube, vídeo H.264 original e áudio AAC decodificados localmente com FFmpeg. Sem conversão no PC no uso normal. |
| 🛠️ **App nativo** | C++20, Vulkan pelo [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon), SDL3 e navegação pelo controle. Title ID próprio no Aurora: `0x58545542`. |
| ⚙️ **Configurações na TV** | Português/inglês/espanhol/árabe, 2 colunas em 4:3, 3/4 em HD, qualidade, tamanho da saída, som, sincronia e legendas. Dicas de botões no estilo Xbox One / Series. |

## Telas

| Início | Tela do vídeo: Próximos, Do canal, Relacionados |
|---|---|
| ![Início](docs/img/home.jpg) | ![Tela do vídeo: Próximos, Do canal, Relacionados](docs/img/watch-next.jpg) |
| **Player** | **Player de Shorts** |
| ![Player](docs/img/player.jpg) | ![Player de Shorts](docs/img/shorts.jpg) |
| **Página de canal (NASA)** | **Resultados da busca com um canal** |
| ![Página de canal (NASA)](docs/img/channel.jpg) | ![Resultados da busca com um canal](docs/img/search-results.jpg) |
| **Início do Music** | **Explorar no Music** |
| ![Início do Music](docs/img/music-home.jpg) | ![Explorar no Music](docs/img/music-explore.jpg) |
| **Tocando agora no Music** | **Busca no Music com o resultado principal** |
| ![Tocando agora no Music](docs/img/music-now.jpg) | ![Busca no Music com o resultado principal](docs/img/music-search.jpg) |
| **Biblioteca com Seus vídeos** | **Tamanho do texto: Maior** |
| ![Biblioteca com Seus vídeos](docs/img/library.jpg) | ![Tamanho do texto: Maior](docs/img/text-size.jpg) |
| **Configurações em seções** | **"Sair do Tube360?"** |
| ![Configurações em seções](docs/img/settings.jpg) | !["Sair do Tube360?"](docs/img/exit.jpg) |

| **Celular como controle: a página no celular ao lado da TV** |
|---|
| ![Celular como controle: a página no celular ao lado da TV](docs/img/phone-remote.jpg) |

<sub>Capturas do app de PC da 0.4.1 em modo console, com o mesmo código do app, renderizadas no PC (mostram o layout, não a taxa de quadros do Xbox). Uma conta fictícia Demo roda sobre gravações; os canais, vídeos e páginas do Music são dados públicos reais do YouTube, buscados uma vez e guardados em cache. A imagem do celular como controle põe um print real do navegador de um celular ao lado da captura da TV. Nenhuma conta pessoal, token ou celular de alguém foi usado, como descrito no [registro das capturas](docs/SCREENSHOTS.md). As capturas não medem o desempenho do Xbox.</sub>

---

## Por que Tube360

O Xbox 360 ainda pode ser a TV da sala. O Tube360 reúne a sua conta, o controle, transmissões ao vivo perto do ao vivo, áudio original e uma caixa Cast no mesmo app. Você abre um título próprio no Aurora e assiste sem manter outro computador ligado ou entrar no Xbox Live.

Os perfis 720p60 e 1080p ampliam as opções; a cadência e a resolução efetivas dependem do vídeo, da rede e da carga do console. O app pode reduzir a qualidade para continuar tocando. A integração com o YouTube é não oficial e pode mudar.

## Como funciona

```mermaid
flowchart LR
    YT["YouTube / CDN de mídia"] <-->|HTTPS| X["Xbox 360 · Tube360<br/>Interface · conta · Música · H.264/AAC"]
    P["YouTube no celular"] <-->|DIAL / lounge| X
    X -->|Controle Cast v2| N["Nest / caixa Google Cast"]
    YT -->|URL da faixa escolhida| N
```

O caminho normal é H.264/AAC nativo. Automático prefere detalhe até 1080p (na saída SD, 480i/480p/576i, para em 480p: uma fonte maior só seria reduzida); 720p60 prioriza cadência; 1080p30 limita a escolha a fontes de até 30 fps. O perfil é uma preferência, não uma garantia de 60 fps sustentados: o player pode reduzir a apresentação a 30 fps e escolher uma fonte direta mais leve. 720p30 é a meta do console; o desempenho precisa ser conferido no seu Xbox e conteúdo.

Escolha 480p, 360p, 240p ou 144p fixos nas Configurações ou no menu Qualidade do player (Y quando não houver ação do SponsorBlock). Durante o vídeo, a lista oferece somente as fontes H.264/AAC disponíveis nele. A seleção manual mantém altura, posição e pausa; pressão sustentada mostra um aviso e não troca a fonte. Uma qualidade salva indisponível mostra erro e permite escolher outra. Voltar a Automático reativa a escada adaptativa. Sem vídeo ativo, Configurações salva um padrão entre as sete opções.

O **1080p30 nativo** passa a usar os kernels VMX medidos no Xenon, seis workers FRAME em `0,2,4,1,3,5` e uma fila de imagens maior, com orçamento limitado. Fontes H.264 de 1080 linhas com taxa conhecida até 30,1 fps omitem o filtro de deblock; fontes menores, de taxa desconhecida ou maior mantêm o filtro completo. Para religá-lo também em 1080p, salve `h264_loop_filter=full` em `settings.txt` e reabra o app; a cadência pode cair. O decoder isolado mediu 22,57 ms/quadro; a reprodução integrada com interface, som e rede passou no Xbox do dono em 25/11/2026. A fonte 1080p também pode ser reduzida para saída 720p; **saída 1080p nativa pede HDMI e 1080p progressivo no painel do Xbox**. Em saída 720p, a redução pode serrilhar nos movimentos rápidos. Consulte os [resultados finais do console](docs/CONSOLE-032-FINAL.md).

[Arquitetura e qualificação](docs/STANDALONE.md).

## Requisitos

- Xbox 360 que execute código não assinado: **BadUpdate** (testado com XeUnshackle), **RGH** ou **JTAG**.
- Aurora, FSD ou XeXMenu para abrir `.xex`; armazenamento gravável para configurações, conta e identidade Cast.
- Internet no console e data/hora corretas para HTTPS. Cabo é preferível para fontes com bitrate alto; o consumo da mídia original varia.
- Para Nest: caixa Google Cast já configurada, com internet e alcançável pelo Xbox na mesma rede local. Para descoberta pelo celular: mesma rede e multicast liberado.
- Para saída 1080p nativa: HDMI e **1080p progressivo selecionado no painel do Xbox**. Escolher 1080p no Tube360 não muda o sinal HDMI; modos incompatíveis mantêm framebuffer 720p.

## Instalação em 3 passos

### 1. Copie a pasta do app

Baixe o ZIP ou .7z em [Releases](https://github.com/revive360/tube360/releases), extraia e copie a pasta `Tube360` inteira para `Hdd1:\Games\Tube360\` ou `Usb0:\Apps\Tube360\`. Mantenha `default.xex` (lançador), `tube360.xex` (app), as quatro fontes `noto-sans-arabic-*.ttf` e as licenças juntos. As fontes `inter-*.ttf` são opcionais: o app leva uma cópia e usa primeiro as que estiverem ao lado. Os arquivos `.example.txt` ficam inativos até serem renomeados.

### 2. Abra pelo Aurora, FSD ou XeXMenu

Adicione a pasta aos caminhos do Aurora e faça uma varredura, ou abra `default.xex` no gerenciador de arquivos. O Tube360 tem título próprio: `0x58545542`.

### 3. Escolha um vídeo e assista

Conecte o Xbox à internet, confira data e hora e navegue pelo controle. Não é preciso Xbox Live. Busca e vídeos públicos funcionam sem login; a conta abaixo é opcional.

### Conta do YouTube (opcional)

Abra **Configurações → Conta do YouTube → A**. No navegador do celular ou computador, abra a URL exibida na TV (normalmente [google.com/device](https://www.google.com/device)), digite o código e autorize sua conta. Volte ao Tube360 para usar a conta conectada. A senha não é digitada no Xbox; celular não é requisito para assistir.

A autorização fica em `yt-console-account.json`, ao lado do XEX. Use Sair da conta antes de compartilhar a pasta; nunca inclua esse arquivo, identidades Cast, logs ou registros de posse em uma release. O token de TV não garante acesso a todo vídeo ou endpoint de Música.

> Uso todo dia na minha conta Premium, sem aviso até agora; é um cliente não oficial, pode mudar; use conta secundária se preferir.

O token fica só no console, ao lado do XEX. Não vai para o site nem para um serviço do Tube360. Nunca compartilhe a pasta com a sessão salva.

### Google Nest / caixa Cast (opcional)

Ache o IP em **Google Home → dispositivo → Configurações → Informações do dispositivo** (detalhes de rede/IP), ou na lista de dispositivos conectados/DHCP do roteador. Os nomes dos menus variam com a versão do Home. Reserve o IP no DHCP para ele não mudar.

Copie `nest.example.txt` para `nest.txt`, substitua o endereço e preserve as duas linhas:

```text
192.0.2.20 8009
Google Cast speaker
```

`192.0.2.20` é um endereço de documentação: troque pelo IP local real da caixa. A primeira linha é **host, espaço, porta** (8009 se omitida); a segunda é o nome exibido, que pode ter espaços. Essas duas linhas precisam conter os valores, sem comentários antes deles. Depois escolha **Configurações → Som → Caixa**, ou pressione **X** no player.

A caixa baixa o áudio do próprio YouTube. Ela precisa de internet e de Wi-Fi funcionando entre ela e o console. Quedas breves são toleradas, mas a TV só assume depois da confirmação de silêncio da caixa; uma queda pode deixar um intervalo sem som. **Saia do vídeo com B antes de fechar o app**, dando tempo para o STOP chegar à caixa. Saída forçada ou Wi-Fi perdido podem deixar o áudio tocando.

### Transmitir pelo celular (opcional)

Abra **Celular** no Tube360. No app oficial do YouTube, use **Configurações → Assistir na TV → Inserir código da TV** e digite o código desse painel. Esse código é diferente do login da conta. Em redes que permitem descoberta, o Tube360 também aparece em Transmitir como `YouTube 360`. Não precisa de receptor Node no modo console.

### Atualizações assinadas

**Configurações → Atualizações do app** mostra versão instalada, candidata e tamanho. **A Atualizar** baixa e confere Ed25519/SHA-256; **B** volta ou cancela. A Home também avisa quando há uma versão nova com um aviso que aponta para **Configurações → Sistema** (sem botão próprio); **Menu** verifica de novo dentro do painel. Reabra **default.xex** para instalar; se o início não for confirmado, a próxima abertura restaura o anterior.

**Vindo da v0.3.0/v0.3.1:** feche o app, guarde a pasta antiga como reserva e copie a pasta nova completa uma última vez. Mantenha `default.xex`, `tube360.xex` e as quatro fontes `noto-sans-arabic-*.ttf` juntos (as `inter-*.ttf` são opcionais); preserve configurações/conta se desejar, mas não traga journals/candidatos de atualização antigos. Depois disso, as atualizações do app chegam pela própria interface. Reserve espaço para o app instalado, o candidato e a reserva. [Detalhes e recuperação](docs/UPDATES.md).

O árabe está em **Configurações → Idioma** (`lang=ar`). Títulos árabes funcionam em qualquer idioma da interface. Blocos de texto seguem da direita para a esquerda; menus e direções do controle mantêm suas posições. RB alterna o teclado de busca árabe para latim. Copie a pasta completa uma vez na atualização para incluir as fontes Noto; atualizações só do executável não adicionam fontes ausentes. Fontes, licenças, memória e limites atuais: [texto árabe](docs/ARABIC.md).

## Controles

As dicas usam o estilo Xbox One / Series (Menu / View correspondem a Start / Back no controle do 360).

| Onde | Botão | Ação |
|---|---|---|
| Início / navegação | A · X · Y | Abrir / assistir · Assistir mais tarde · Buscar |
| | Esquerda na primeira coluna | Menu lateral |
| | View | Ações do card: canal, Assistir mais tarde ou rádio (o View é o botão de opções em toda tela; o Menu pausa onde algo toca, busca no teclado e verifica de novo no painel de atualização) |
| | B | Voltar uma página |
| Teclado de busca | A · X · Y · Menu | Digitar · Apagar · Espaço · Buscar |
| Busca / resultados | LB | Filtros; A aplica, B descarta as alterações |
| Teclado de busca | Direita após a última tecla · Cima / Baixo · A | Sugestões e recentes · Escolher · Buscar na hora |
| Player | A / Menu | Pausar / continuar (A ativa a opção focada quando há painel aberto) |
| | Direção com barra oculta | Mostrar a linha do tempo |
| | Esquerda / Direita na linha do tempo | −10 s / +10 s |
| | Baixo na linha do tempo · Cima nos ícones | Opções abaixo da linha do tempo · Voltar à linha do tempo |
| | Esquerda / Direita, depois A | Selecionar / ativar ícone: legenda, qualidade, som, timer, áudio, gostei, não gostei, canal ou ao vivo |
| | LB / RB | Vídeo anterior / próximo |
| | Y · X | Pular/voltar no SponsorBlock ou abrir Qualidade · Assistir mais tarde |
| | LT / RT | Segure para voltar / avançar; acelera, solte para continuar |
| | B | Fechar um nível por vez, depois sair do vídeo |
| | View | Mostrar / esconder a linha de opções (o Menu pausa, então o View assumiu o papel antigo dele) |
| Música, Tocando agora | LB / RB · LT / RT | Faixa anterior / próxima · Abas A seguir, Letra e Relacionados |
| | B | Parar e limpar fila; voltar à página de origem |
| Configurações | Cima / Baixo · Esquerda / Direita · A / B | Escolher linha · Mudar valor · Abrir / Voltar |
| Próximo vídeo | A / B | Assistir agora / Cancelar |
| Aviso do timer | A / B | +15 min / Cancelar |

## Configuração

Use Configurações na TV; os valores ficam em `settings.txt` ao lado do XEX. Os [exemplos do pacote](docs/RELEASE.md) explicam as chaves editáveis.

| Arquivo | Função |
|---|---|
| `settings.txt` | `lang=en\|pt\|es\|ar`, `cols=3\|4`, `quality=720\|480\|360`, `sound=tv\|nest`, `sync_ms`, `sponsorblock=off\|button\|auto`, `video_mode=auto\|720p60\|1080p30\|480p\|360p\|240p\|144p`, `output_height=480\|720\|1080`, `text_size=0\|1\|2` (Normal, Grande, Maior; o antigo `large_text=on` vale Grande), `video_fit=fit\|fill`, `h264_loop_filter=auto\|full`, `audio_preference=original\|interface`, `error_reports=on\|off` (ligado por padrão), legendas e alvo do timer. |
| `nest.txt` | Host e porta opcional da caixa na linha 1; nome exibido na linha 2. |
| `marca.txt` | Nome personalizado na linha 1 e `retangulo` opcional na linha 2. |
| `net_log.txt` | Destino UDP de depuração (`<IP-PC> <porta>`). Mantenha privado. |

`quality.txt` / `audio.txt` legados são lidos quando não existe `settings.txt`. O áudio original é preferido mesmo quando o YouTube marca uma dublagem automática como padrão. A preferência pelo idioma da interface recua para o original se não houver faixa correspondente. Tamanho da saída é separado da qualidade da fonte.

## Compilando do fonte

**Build de PC para desenvolvimento**, com SDL3, headers Vulkan, `glslangValidator`, CMake, compilador C++20 e bibliotecas de desenvolvimento FFmpeg (ou o build local fixado pelo script):

```bash
cmake -S client -B client/build -DCMAKE_BUILD_TYPE=Release
cmake --build client/build -j2
XT_ASSETS="$PWD/client/assets" ./client/build/tube360
```

Sem `XT_ASSETS`, o diretório padrão é `assets/` relativo ao diretório atual. Para teste isolado, use uma cópia gravável separada das fontes/configurações. Setas, Enter=A, Esc=B, Backspace=X, Tab=Y, PageUp/PageDown=LB/RB, F2=Menu e F10=View; controle também funciona.

**Build de Xbox** exige [xsdk](https://github.com/xenosworks/xsdk), [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon) e [SDL-xenon](https://github.com/xenosworks/SDL-xenon) compilados, e o toolchain GCC do xsdk:

```bash
export XSDK_DIR=~/src/xsdk V4X_DIR=~/src/vulkan4xenon
export SDL3_XENON_DIR=~/src/SDL-xenon/build-xsdk XSDK_TOOLCHAIN=~/xsdk-gcc
TUBE360_VERSION=0.4.1 TUBE360_BUILD_ID=<acima do build publicado> TUBE360_F33_BENCH=OFF TUBE360_F40_BENCH=OFF tools/build-xbox.sh
python3 tools/package-xbox.py --version 0.4.1
```

O build gera `client/build-x360/tube360.xex`. O empacotador instala o lançador como `Tube360/default.xex` e o app como `Tube360/tube360.xex` em `.work/releases/tube360-v0.4.1-xbox360.zip`, com fontes, exemplos comentados e avisos de licença. Ele usa uma lista explícita de arquivos, nunca uma pasta já usada no console. Não publica. [Dependências de build](docs/BUILD.md) · [Empacotamento e fontes/relink correspondentes](docs/RELEASE.md)

## Estrutura do projeto

```text
client/          app nativo Xbox/PC, interface, player, conta, Música, Cast e HTTPS
bench/, tests/   fixtures isoladas e medições de desempenho
docs/            arquitetura, protocolo, build e instruções de release
tools/           builds e empacotamento
```

## Limitações e solução de problemas

- Transmitir pelo celular: pareie com o código de TV do painel **Celular** (app do YouTube → Configurações → Assistir na TV → Inserir código da TV). O console ainda não aparece sozinho na lista de transmissão do celular, porque não consegue entrar no grupo de descoberta da rede. Se outro receptor da sua rede usar o mesmo nome, o celular pode transmitir para ele.
- A integração com o YouTube é não oficial e pode mudar ou ser bloqueada. Restrições de idade/região, DRM e conteúdo pago não são contornadas; login não garante acesso à mídia. Atualize o feed ou tente mais tarde.
- 720p60/1080p30 são perfis de fonte. O Xbox pode reduzir cadência ou resolução sob carga. Confira o estado real no player; 1080p nativo exige o modo HDMI do painel descrito acima. Sem promessa de 1080p60, HDR, VP9 ou AV1.
- Música tenta o catálogo musical da TV com o login existente antes da reserva pública, identificada na tela. Música da conta foi validada no Xbox do dono em 25/11/2026; a paridade de recomendações com o Music da TV não é garantida. [Funcionamento](docs/MUSIC-ACCOUNT.md). Letras são opcionais. Legendas ao vivo e Nest em live direta ainda não estão implementados; lives usam som na TV.
- Texto vazio ou saída ao abrir: copie a pasta inteira de novo (os dois `.xex`). As fontes Inter da interface vêm dentro do `tube360.xex` (os TTF ao lado, quando existem, valem primeiro); a interface em árabe ainda precisa das quatro `noto-sans-arabic-*.ttf` ao lado. Falha de HTTPS: confira relógio do console e internet/DNS.
- Caixa indisponível ou sem som: confira IP, internet e Wi-Fi dela; desative isolamento de convidados/clientes entre Xbox e caixa, depois tente X. Não é pareamento Bluetooth. Falta de confirmação de silêncio pode atrasar o som na TV.
- Caixa continua tocando após sair: reconecte o Wi-Fi e reabra o Tube360 para concluir o STOP pendente salvo, ou interrompa o Cast pelo Google Home. Saia da reprodução com B antes de fechar; o encerramento espera até cinco segundos, mas não consegue parar uma caixa inacessível.
- Celular não encontra o Tube360: use o código de TV do painel Celular, permita descoberta local e confira acesso ao YouTube nos dois aparelhos. Código da conta e código Cast são separados.
- Xbox não desliga a TV: o console não tem HDMI-CEC; use o desligamento sem sinal da TV. O modo console não desliga um PC independente.

## Próximos passos

Na fila:

- [ ] TVs 4:3 com a imagem ajustada à tela ([#43](https://github.com/revive360/tube360/issues/43))
- [ ] Controle de mídia do Xbox 360 ([#13](https://github.com/revive360/tube360/issues/13), precisa de ajuda)
- [ ] Lives com menos atraso e som no Nest durante a live ([#44](https://github.com/revive360/tube360/issues/44))
- [ ] Banner do canal que carrega tarde ([#25](https://github.com/revive360/tube360/issues/25))
- [ ] Testes físicos em consoles Fat, com os logs que vocês mandarem
- [ ] Árabe revisado por quem fala a língua

Depois:

- [ ] DeArrow (títulos e capas melhores)
- [ ] O console aparecer sozinho na lista de transmissão do celular
- [ ] Achar o alto-falante sozinho
- [ ] As suas recomendações do YouTube Music com conta Premium

Entregue na 0.4.1: YouTube Music reconstruído, player de Shorts, fileiras na tela do vídeo, celular como controle, vídeos de membros tocando, tamanho do texto e Seus vídeos. [CHANGELOG.md](CHANGELOG.md) registra cada entrega.

## IA e verificação

**Feito com ajuda de IA, revisado e testado no Xbox do dono.** A IA ajuda no desenvolvimento; as decisões e a revisão são humanas. Placas Fat continuam sem teste físico, e o árabe ainda precisa de revisão nativa.

**VirusTotal (0.3.2):** [zip](https://www.virustotal.com/gui/file/a27f8cdc408194523e6f8813cac92f00c8f5e439c3f416349c198b8da2c6e53f) 0/63 · [default.xex](https://www.virustotal.com/gui/file/c710cfc83c4c6a47fa380d99dd1b9aee5110cf339c69dde6e16569d8f8793bde) 0/57 · [tube360.xex](https://www.virustotal.com/gui/file/7ca9fa0e387392494453a75d94869afd0513d1e4126f7274d8e314d4bb2694c7) 0/60. O VirusTotal não abre zip desse tamanho, então os dois executáveis foram analisados separados. Os hashes dos pacotes acompanham os arquivos na release.

## SponsorBlock

Em **Configurações → SponsorBlock**, escolha **Desligado**, **Botão "Pular" (padrão)** ou **Pular sozinho**.
O botão **Y** pula ao fim do trecho marcado; no automático, o aviso oferece **Y Voltar** por seis segundos
depois do seek. Voltar permite assistir ao trecho sem outro pulo nessa abertura. Fora de uma ação de pular/voltar, Y abre Qualidade; A aplica a escolha e B fecha sem mudar. Patrocínios, autopromoção e lembretes de inscrição entram; vinhetas e encerramentos
continuam. As marcas aparecem na linha do tempo. Os trechos são marcados pela comunidade e podem errar.
O seek é o mesmo para vídeos transmitidos pelo celular e som no Nest; lives e Music só com áudio ficam de fora.
Em `settings.txt`, a opção é `sponsorblock=off|button|auto`.

Trechos: [SponsorBlock, sponsor.ajay.app](https://sponsor.ajay.app/), pela comunidade SponsorBlock,
sob [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/). Este é um projeto não comercial;
a licença dos dados é separada do código MIT do app. A consulta envia só quatro caracteres hexadecimais do
SHA-256 do vídeo e escolhe a resposta localmente. Há cache limitado à sessão; falha da API não gera erro na tela.

## Revive360

O Tube360 mora na organização [Revive360](https://github.com/revive360), uma casa para homebrew open source de Xbox 360. Ele saiu de `PedroHenrique0713/tube360` em 2026-11-25; os links antigos redirecionam. [O que a mudança significa para apps antigos](docs/REPOSITORY-TRANSFER.md).

**Aviso de risco:** Homebrew pode causar banimento da conta/console no Xbox Live, perda de dados ou dano ao console. Use por sua conta e risco. A Revive360 é independente da Microsoft. Software **como está**, pela licença; nenhum selo ou revisão garante segurança, acesso ao serviço ou compatibilidade.

**Privacidade:** relatórios de erro opcionais vêm ligados; [veja o que é enviado e como desligar](docs/PRIVACY.md). Login e tokens ficam no console; nunca os inclua manualmente em issues ou logs.

**Responsabilidade:** Dono: [@PedroHenrique0713](https://github.com/PedroHenrique0713). Licença: MIT. Ser membro não é selo. Segurança: no repositório, **Security → Report a vulnerability**. Bugs e ideias: [issues](https://github.com/revive360/tube360/issues).

## Créditos e licença

O Tube360 tem [licença MIT](LICENSE). Você pode usar, mudar e compartilhar. Mantenha o aviso de copyright, ou seja, dê o crédito. As partes de terceiros e as licenças delas estão em [THIRD_PARTY.md](THIRD_PARTY.md). Valeu ao **FFmpeg** e aos projetos **xsdk / vulkan4xenon / SDL-xenon**, que tornaram possível homebrew moderno no 360.

Feito por [@PedroHenrique0713](https://github.com/PedroHenrique0713).

> [!IMPORTANT]
> O Tube360 é um projeto independente. Não tem ligação, aprovação nem patrocínio do Google, do YouTube ou da Microsoft. "YouTube" e "Xbox" são marcas dos seus donos. Use para uso pessoal, por sua conta, e respeite os termos dos serviços que você conecta.

<p align="center"><b>Curtiu? Uma ⭐ no repositório é o melhor obrigado.</b></p>
