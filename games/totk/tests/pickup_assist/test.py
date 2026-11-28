"""Native pickup callback/veneer fixtures against the private decompressed1.4.3 NSO; no game runs."""
import argparse
import pathlib
import subprocess
import tempfile
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--main-image',required=True,type=pathlib.Path)
a=p.parse_args()
source=pathlib.Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix='totk-pickup-') as work:
    for name in ('native','drop'):
        binary=pathlib.Path(work)/name
        subprocess.run(['xcrun','clang','-std=c11','-O1','-Wall','-Wextra','-Werror',str(source/(name+'.c')),'-o',str(binary)],check=True)
        subprocess.run([str(binary),str(a.main_image.resolve(strict=True))],check=True,timeout=30)
