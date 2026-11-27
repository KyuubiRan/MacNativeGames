import pathlib
import subprocess
import tempfile

source=pathlib.Path(__file__).with_name('probe.m')
with tempfile.TemporaryDirectory(prefix='totk-hud-modes-') as work:
    binary=pathlib.Path(work)/'probe'
    subprocess.run(['xcrun','clang','-std=c11','-fobjc-arc','-Wall','-Wextra','-Werror','-Wno-deprecated-declarations',
                    '-I'+str(source.parents[2]/'third_party/d2r_gfx/gfx/nvn/include'),str(source),
                    '-framework','Cocoa','-framework','Metal','-framework','CoreVideo','-framework','QuartzCore',
                    '-framework','GameController','-framework','IOKit','-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True,timeout=30)
