"""Convert the local MIT Fluent glyphs to fixed-point cubic outlines. No runtime dependency."""
import xml.etree.ElementTree as ET
from pathlib import Path
from fontTools.svgLib.path import parse_path
from fontTools.pens.recordingPen import RecordingPen
import json
root=Path(__file__).parent
names='copy|clipboard_paste|cut|select_object|save|arrow_undo|arrow_redo|search|arrow_left|arrow_right|arrow_up|arrow_down|home|folder|desktop|pin|window|window_multiple|square|subtract|dismiss|tab_add|tab|arrow_sync|keyboard|cursor|tap_single|settings|apps|lock_closed|grid|clipboard|play|pause|stop|previous|next|speaker_2|speaker_mute|speaker_1|camera|image|video|calendar|calculator|weather_sunny|globe|link|star|heart|person|people|mail|alert|chat|info|delete|edit|arrow_download|arrow_upload|zoom_in|zoom_out|document|flash'.split('|')
assert len(names)==len(set(names))==64
out=['// Microsoft Fluent UI System Icons. MIT, see fluent/LICENSE.']
for i,name in enumerate(names):
 svg=ET.parse(root/'fluent'/(name+'.svg')).getroot()
 assert svg.get('viewBox')=='0 0 24 24'
 data=[]
 for element in svg:
  assert element.tag.endswith('path') and not element.get('transform'),name
  pen=RecordingPen()
  parse_path(element.get('d'),pen)
  data.append(-1 if element.get('fill-rule')=='evenodd' else -2)
  for command,points in pen.value:
   data.append({'moveTo':1,'lineTo':2,'curveTo':3,'closePath':4,'endPath':4}[command])
   data.extend(round(x*256) for p in points for x in p)
 assert data
 out.append('static const short v%d[]={%s,0};'%(i,','.join(map(str,data))))
out.append('static const short* const outlines[]={'+','.join('v%d'%i for i in range(64))+'};')
(root/'icons.inc').write_text('\n'.join(out))

