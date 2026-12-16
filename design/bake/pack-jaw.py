"""Compact first-view geometry. Preserve vertex order for the strain rows."""
from pathlib import Path
import json,struct,gzip
import numpy as np
d=Path('site/data/sockets')
m=json.loads((d/'manifest.json').read_text())
out=Path('site/assets/scope')
for key in ['mandible','teeth']:
 file=m['static']['meshes'].get(key)
 if not file:continue
 b=(d/file).read_bytes()
 offset=20+struct.unpack_from('<I',b,12)[0]
 j=json.loads(b[20:offset])
 def array(i):
  a=j['accessors'][i]
  v=j['bufferViews'][a['bufferView']]
  return np.frombuffer(b,{5126:'<f4',5125:'<u4',5123:'<u2'}[a['componentType']],a['count']*(3 if a['type']=='VEC3' else 1),offset+8+v.get('byteOffset',0)+a.get('byteOffset',0))
 p=j['meshes'][0]['primitives'][0]
 xyz=array(p['attributes']['POSITION'])
 normals=array(p['attributes']['NORMAL'])
 faces=array(p['indices'])
 if len(j['meshes'])!=1 or faces.max()>=65536 or abs(xyz).max()>=128:continue
 data=struct.pack('<II',xyz.size//3,faces.size)+np.rint(xyz*256).astype('<i2').tobytes()+np.rint(normals*127).astype('i1').tobytes()+faces.astype('<u2').tobytes()
 sha=next(f['sha256'] for f in m['files'] if f['path']==file)
 (out/(sha[:16]+'.gz')).write_bytes(gzip.compress(data,6,mtime=0))
