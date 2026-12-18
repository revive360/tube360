"""Miniaturas para os ids da Home da conta do replay (video000001..8): sddefault JPEG 640x480 e mqdefault de reserva."""
import json

def add(b):
    from PIL import Image
    replay=b/'replay';manifest=json.loads((replay/'responses.json').read_text())
    if any(r['url'].endswith('/video000001/sddefault.jpg') for r in manifest['requests']):return
    Image.new('RGB',(640,480),(40,90,160)).save(replay/'sd.jpg',quality=80)
    for i in range(1,9):
        vid=f'video{i:06d}'
        for name,file in (('sddefault','sd.jpg'),('mqdefault','art.png')):
            manifest['requests'].insert(0,dict(url=f'https://i.ytimg.com/vi/{vid}/{name}.jpg',file=file,fields={}))
    (replay/'responses.json').write_text(json.dumps(manifest))

