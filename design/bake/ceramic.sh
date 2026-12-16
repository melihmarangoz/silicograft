set -eu
export EGL_PLATFORM=surfaceless MESA_SHADER_CACHE_DISABLE=true TMPDIR="$PWD/design/work"
python3 design/bake/trace.py 2048 2048 2 ceramic-depth
python3 design/bake/trace.py 1440 1440 2 ceramic-throat-depth
python3 - <<'PY'
import numpy as np
from PIL import Image
for tag,name,w in [('','pores',1320),('-throat','throat',968)]:
 a=np.load('design/work/sceramic'+tag+'-depth.npy')
 im=Image.fromarray((np.clip(a,0,1)*255).astype('uint8')).resize((w,w),Image.Resampling.LANCZOS)
 im.save('site/assets/'+name+'.webp',quality=78,method=6)
PY
