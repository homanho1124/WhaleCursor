from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import label, find_objects, binary_dilation
import sys,json,hashlib
names=['idle','runA','runB','tapL','tapR','drag','scroll','happy','volume','dizzy','open','sleep','wake','runMid']
dirs=['NW','N','NE','W','CENTER','E','SW','S','SE']
W,H=240,250
root=Path(sys.argv[1])
out=Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
assets=[];info=[]
contact=Image.new('RGB',(9*112,14*136),'#e8edf5')
d=ImageDraw.Draw(contact)
for si,name in enumerate(names):
 p=root/(name+'.png')
 im=Image.open(p).convert('RGBA');ar=np.array(im);a=ar[:,:,3]
 labels,n=label(a>36);counts=np.bincount(labels.ravel());counts[0]=0;boxes=find_objects(labels)
 largest=sorted(range(1,len(counts)),key=lambda x:counts[x],reverse=True)[:9]
 assert len(largest)==9 and min(counts[i] for i in largest)>im.width*im.height*.012,(name,[(i,counts[i]) for i in largest])
 # The image model does not adhere perfectly to equal-size cells; segment each
 # actual opaque silhouette and select grid order by component centroids.
 centers={i:((boxes[i-1][1].start+boxes[i-1][1].stop)/2,(boxes[i-1][0].start+boxes[i-1][0].stop)/2) for i in largest}
 ordered=sorted(largest,key=lambda i:centers[i][1]);ordered=sum([sorted(ordered[i:i+3],key=lambda j:centers[j][0]) for i in range(0,9,3)],[])
 for row in range(3):
  assert max(centers[i][1] for i in ordered[row*3:row*3+3])-min(centers[i][1] for i in ordered[row*3:row*3+3])<im.height*.17,(name,'row arrangement')
 # Preserve separate marks (hearts, sparkles) only when near a character.
 assoc={i:[i] for i in largest}
 for k in range(1,len(counts)):
  if k in assoc or counts[k]<8:continue
  y,x=boxes[k-1];cx=(x.start+x.stop)/2;cy=(y.start+y.stop)/2
  def dist(i):
   xx,yy=centers[i];return ((cx-xx)/(im.width/3))**2+((cy-yy)/(im.height/3))**2
  i=min(largest,key=dist)
  if dist(i)<.39:assoc[i].append(k)
 # Match head/body scale to the reference regular cell size; do not upscale
 # sleeping / curled poses just because they are shorter.
 scale=198/(im.height/3*.89)
 for j,i in enumerate(ordered):
  comp=np.isin(labels,assoc[i]);mask=binary_dilation(comp,iterations=2)
  yx=np.argwhere(mask&a.astype(bool))
  y0,x0=yx.min(0);y1,x1=yx.max(0)+1
  if x0==0 or y0==0 or x1==im.width or y1==im.height: print('NOTICE sheet edge',name,dirs[j],(x0,y0,x1,y1))
  sub=ar[y0:y1,x0:x1].copy();sub[:,:,3]*=mask[y0:y1,x0:x1].astype('uint8')
  body=Image.fromarray(sub,'RGBA');sc=min(scale,215/body.width,219/body.height)
  body=body.resize((max(1,round(body.width*sc)),max(1,round(body.height*sc))),Image.Resampling.LANCZOS)
  cell=Image.new('RGBA',(W,H),(0,0,0,0));cell.alpha_composite(body,((W-body.width)//2,H-19-body.height))
  # original transparency, no pre-made background, only packaged directional artwork
  cell.save(out/f'{name}-{dirs[j]}.png')
  px=np.asarray(cell,dtype=np.uint16);rgb=(px[:,:,:3]*px[:,:,3:4]+127)//255
  bgra=np.concatenate((rgb[:,:,::-1],px[:,:,3:4]),axis=2).astype(np.uint8).tobytes();assets.append(bgra)
  info.append({'id':si*9+j,'pose':name,'direction':dirs[j],'source':p.name,'bounding_box':[int(x0),int(y0),int(x1),int(y1)],'hash':hashlib.sha256(bgra).hexdigest()})
  thumb=cell.copy();thumb.thumbnail((108,112));bg=contact.crop((j*112,si*136,(j+1)*112,(si+1)*136)).convert('RGBA');bg.alpha_composite(thumb,((112-thumb.width)//2,0));contact.paste(bg.convert('RGB'),(j*112,si*136))
  d=ImageDraw.Draw(contact);d.text((j*112+4,si*136+113),name+' '+dirs[j],fill='#243144')
 assert len({x['hash'] for x in info[-9:]})==9,name
 print(name,'9 independent poses',im.size)
assert len(assets)==14*9
(out.parent/'frames.bin').write_bytes(b''.join(assets))
(out.parent/'frames.h').write_text(f'#pragma once\nconstexpr int ASSET_W={W}, ASSET_H={H}, ASSET_COUNT={len(assets)};\n')
(out.parent/'atlas-manifest.json').write_text(json.dumps(info,indent=2))
contact.save(out.parent.parent/'WhaleCursor-9direction-actions.png')
print('total',len(assets),'directional assets',len(b''.join(assets)),'bytes')
