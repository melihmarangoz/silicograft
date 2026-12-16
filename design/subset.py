from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from pathlib import Path
out=Path('site/assets/fonts')
for name,axes in [('BricolageGrotesque',dict(opsz=96,wdth=94,wght=520)),('Geologica',dict(wght=400,slnt=0,CRSV=0,SHRP=72))]:
 f=TTFont('design/work/fonts/'+name+'.ttf')
 copyright=f['name'].getDebugName(0)
 instantiateVariableFont(f,axes,inplace=True)
 opt=subset.Options()
 opt.layout_features+=['tnum']
 s=subset.Subsetter(options=opt)
 s.populate(unicodes=[*range(32,255),*map(ord,'ÇçĞğİıÖöŞşÜü–—’“”…−β™')])
 s.subset(f)
 assert not set(map(ord,'çğıİöşü'))-f.getBestCmap().keys()
 if name=='Geologica':assert 946 in f.getBestCmap()
 f.flavor='woff2'
 f.save(out/(name+'.woff2'))
 lic=(out/'OFL-IBMPlex.txt').read_text()
 (out/('OFL-'+name+'.txt')).write_text(copyright+'\n'+lic[lic.index('\n'):])
