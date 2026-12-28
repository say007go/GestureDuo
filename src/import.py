"""Build-time import. No command lines are copied from either source."""
import json,zipfile
from pathlib import Path
base=Path("D:/Arthur's")
z=zipfile.ZipFile(base/'Personal/备份/GestureSign备份文件 12280943.gsb')
m=json.loads((base/'Utilities/MouseInc.json').read_text(encoding='utf-8-sig'))
g={i['Name']:[[list(map(int,p.split(','))) for p in s] for s in i['PointPatterns'][0]['Points']] for i in json.loads(z.read('Gestures.gest'))}
a={}
def row(n):
 return a.setdefault(n,dict(name=n,keys=[],target='',pad=[],mouse=[],ps='',ms='',enabled=1))
for b in json.loads(z.read('Actions.gsa')):
 for r in b.get('Actions',[]):
  n=r['Name']
  d=row(n)
  d['pad']=g[r['GestureName']]
  d['ps']=b.get('MatchString','')
  c=r['Commands'][0]
  t=json.loads(c['CommandSettings'] or '{}')
  d['keys']=[v for k,v in [('Control',17),('Shift',16),('Alt',18),('Windows',91)] if t.get(k)]+t.get('KeyCode',[])
  if n in ['后退','前进','上一窗口','下一窗口']:
   d['keys']={'后退':[18,37],'前进':[18,39],'上一窗口':[18,16,9],'下一窗口':[18,9]}[n]
  if not d['keys']:d['target']={'最大化或还原':'@max','最小化':'@min','切换顶置':'@top','打开浏览器':'@browser'}[n]
shapes={i['Sign']:list(map(list,zip(i['Data'][::2],i['Data'][1::2]))) for i in m['Gestures']}
alias={'窗口最大化/还原':'最大化或还原','窗口最小化':'最小化','关闭标签':'关闭标签页','切换到右侧标签':'向右切换标签页','切换到左侧标签':'向左切换标签页'}
for group in [dict(List=m['MatchGlobal'],Match=[])]+m['MatchCustom']:
 for r in group['List']:
  if not r['Valid']:continue
  k=r['Sign'];n=alias.get(r['Name'],r['Name'])
  if k.startswith('WheelSwitch'):continue
  if n not in a: print('Skipped',n);continue
  d=row(n)
  if d['mouse'] or any(x['mouse']==shapes[k] and (not x['ms'] or not group['Match'] or set(x['ms'].lower().split(';')) & {p.lower() for p in group['Match']}) for x in a.values()):
   print("Duplicate skipped",n,k);continue
  d['mouse']=shapes[k]; d['ms']=';'.join(group['Match'])
order='复制 粘贴 剪切 全选 打开剪贴板 Enter 向左切换标签页 向右切换标签页'.split()
rows=[a.pop(n) for n in order]+list(a.values())
for item in rows:
 ms,ps=item.pop('ms'),item.pop('ps')
 if not item['pad']:item['scope']=ms
 elif not item['mouse']:item['scope']=ps
 elif not ms or not ps:item['scope']=''
 else:item['scope']=';'.join(dict.fromkeys((ms+';'+ps).split(';')))
cfg=dict(mouseOn=1,padOn=1,preview=1,feedback=1,exclude=';'.join(m['Excludes']),actions=rows)
print(len(rows),sum(bool(i['mouse']) for i in rows))
Path('src/default.inc').write_text('LR"DG('+json.dumps(cfg,ensure_ascii=False,separators=(',',':'))+')DG"',encoding='utf8')
