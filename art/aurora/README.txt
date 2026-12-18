Tube360 art for Aurora / Arte do Tube360 no Aurora

EN: Aurora shows a cover, a background and an icon for every title. For Tube360 they are
  GC58545542.asset  cover        BK58545542.asset  background        GL58545542.asset  icon and banner
The app puts them in place by itself, once, a few seconds after it opens. It looks for Aurora's
Data\GameData\58545542_<id> folders (usb0, hdd, usb1 and usb2: the Aurora folder, or the one named in launch.ini)
and replaces ONLY a missing file or Aurora's 2048-byte placeholder. Real art that is already there is never
touched, nothing outside those folders is written, and once the art is in place nothing is written again.
By hand: after Aurora has scanned Tube360 once, copy the three files into Data\GameData\58545542_<id>\ replacing the
small placeholders, then reopen Aurora.
To turn it off, create an empty no-aurora-art.txt beside default.xex.

PT: O Aurora mostra capa, fundo e icone de cada titulo. No Tube360 sao
  GC58545542.asset  capa        BK58545542.asset  fundo        GL58545542.asset  icone e faixa
O proprio app coloca tudo no lugar, uma vez, alguns segundos depois de abrir. Ele procura as pastas
Data\GameData\58545542_<id> do Aurora (usb0, hdd, usb1 e usb2: a pasta Aurora, ou a que o launch.ini indicar)
e troca SO arquivo ausente ou o placeholder de 2048 bytes do Aurora. Arte de verdade que ja esteja la nunca e
tocada, nada fora dessas pastas e gravado e, com a arte no lugar, nada mais e gravado.
A mao: depois que o Aurora varrer o Tube360 uma vez, copie os tres arquivos para Data\GameData\58545542_<id>\ trocando
os placeholders pequenos e reabra o Aurora.
Para desligar, crie um no-aurora-art.txt vazio ao lado do default.xex.

Source and generator / Fonte e gerador: https://github.com/revive360/tube360 (art/aurora, tools/aurora-art.py, docs/AURORA-ART.md)
