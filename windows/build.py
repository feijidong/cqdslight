"""Offline, pinned Windows x64 build. Requires Python 3.12+, LLVM-MinGW, CMake, Ninja, NSIS."""
from pathlib import Path
import os, sys, subprocess, hashlib, shutil, tarfile, re, zipfile
root = Path(__file__).resolve().parent
os.chdir(root)
vendor = root.parent / 'third_party'
build, dist = root/'build', root/'dist'
stage = build/'stage'
for folder in [build,dist,stage]:
    folder.mkdir(exist_ok=True)
prefix='x86_64-w64-mingw32-'
def run(*args):
    subprocess.run(args,check=True)
def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
for line in (vendor/'SHA256SUMS').read_text().splitlines():
    checksum,name=line.split()
    archive=vendor/name
    if sha(archive)!=checksum:
        sys.exit('Bad checksum: '+name)
    stamp=build/(name+'.sha256')
    if not stamp.exists() or stamp.read_text()!=checksum:
        with tarfile.open(archive) as f:
            f.extractall(build,filter='data')
        stamp.write_text(checksum)
flags=['-G','Ninja','-DCMAKE_SYSTEM_NAME=Windows','-DCMAKE_SYSTEM_PROCESSOR=x86_64',
       '-DCMAKE_BUILD_TYPE=Release','-DCMAKE_C_COMPILER='+prefix+'clang',
       '-DCMAKE_CXX_COMPILER='+prefix+'clang++','-DCMAKE_RC_COMPILER='+prefix+'windres',
       '-DCMAKE_INSTALL_PREFIX='+str(stage),'-DCMAKE_PREFIX_PATH='+str(stage),
       '-DCMAKE_FIND_ROOT_PATH='+str(stage),'-DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY',
       '-DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY','-DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY',
       '-DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON','-DCMAKE_SHARED_LINKER_FLAGS=-static -s',
       '-DCMAKE_POLICY_VERSION_MINIMUM=3.10']
def make(src,out,opts=[],target=None):
    folder='build/'+out
    run('cmake','-S',src,'-B',folder,*flags,*['-D'+k for k in opts])
    run('cmake','--build',folder,'-j','8',*(['--target',target] if target else []))
make('build/libde265-1.1.3','de',['ENABLE_SDL=OFF','ENABLE_DECODER=OFF','ENABLE_AVX512=OFF'],'install')
make('build/libheif-1.23.7','heif',['ENABLE_PLUGIN_LOADING=OFF','WITH_LIBDE265=ON','WITH_LIBDE265_PLUGIN=OFF',
    'WITH_X265=OFF','WITH_X264=OFF','WITH_OpenH264_DECODER=OFF','WITH_AOM_DECODER=OFF','WITH_AOM_ENCODER=OFF',
    'WITH_EXAMPLES=OFF','WITH_GDK_PIXBUF=OFF','WITH_LIBSHARPYUV=OFF','BUILD_DOCUMENTATION=OFF','BUILD_TESTING=OFF'],'install')
make('build/libwebp-1.6.0','webp',['BUILD_SHARED_LIBS=OFF','WEBP_BUILD_LIBWEBPMUX=OFF']+
     ['WEBP_BUILD_'+k+'=OFF' for k in 'ANIM_UTILS CWEBP DWEBP GIF2WEBP IMG2WEBP VWEBP WEBPINFO WEBPMUX EXTRAS'.split()],'webpdecoder')
make('build/libjpeg-turbo-3.1.3','jpeg',['ENABLE_SHARED=OFF','WITH_SIMD=OFF','WITH_TURBOJPEG=ON'],'turbojpeg-static')
if '--deps' in sys.argv:
    sys.exit(0)
make(".","main")
if '--qa' in sys.argv:
    run('cmake','--build','build/main','--target','desktop-test','-j','8')
package=dist/'cqdslight'
licenses=package/'Licenses'
licenses.mkdir(exist_ok=True,parents=True)
items={
    'cqdslight.exe':build/'main/cqdslight.exe',
    'libheif.dll':stage/'bin/libheif.dll',
    'libde265.dll':stage/'bin/libde265.dll',
    'Usage.txt':root/'Usage.txt',
}
for name,src in {
    'libjpeg-turbo.md':'libjpeg-turbo-3.1.3/LICENSE.md',
    'README.ijg':'libjpeg-turbo-3.1.3/README.ijg',
    'libpng.txt':'libpng-1.6.59/LICENSE',
    'zlib.txt':'zlib-1.3.2/LICENSE',
    'libwebp.txt':'libwebp-1.6.0/COPYING',
    'webp-patents.txt':'libwebp-1.6.0/PATENTS',
    'lcms2.txt':'Little-CMS-lcms2.20/LICENSE',
    'libtiff.md':'libtiff-v4.7.2/LICENSE.md',
    'libheif.txt':'libheif-1.23.7/COPYING',
    'libde265.txt':'libde265-1.1.3/COPYING'
}.items():
    items['Licenses/'+name]=build/src
for name in ['NOTICE.txt','LLVM-MinGW.txt','HEIF-build.txt','libde265.tar.gz','libheif.tar.gz']:
    items['Licenses/'+name]=vendor/name
def audit(binary):
    report=subprocess.check_output([prefix+'objdump','-p',str(binary)],text=True)
    deps=re.findall(r'DLL Name:\s*(\S+)',report)
    print(binary.name, 'imports', deps)
    if not deps:
        raise RuntimeError('Missing import table')
    system={'kernel32.dll','user32.dll','advapi32.dll','gdi32.dll','shell32.dll',
            'ole32.dll','gdiplus.dll','dwmapi.dll','comctl32.dll','shlwapi.dll',
            'ntdll.dll','ucrtbase.dll','msvcrt.dll','oleaut32.dll','comdlg32.dll'}
    for name in deps:
        dll=name.lower()
        if not (dll.startswith('api-ms-win-') or dll in system or dll in items):
            sys.exit('Unbundled dependency: '+dll)
install,uninstall=[],[]
for name,src in items.items():
    out=package/name
    if name.endswith(('.dll','.exe')):
        audit(src)
    if name=='Usage.txt':
        out.write_bytes(src.read_text(encoding='utf-8').replace('\n','\r\n').encode('utf-8-sig'))
    else:
        shutil.copyfile(src,out)
    winname=name.replace('/','\\')
    directory='\\Licenses' if '/' in name else ''
    install.extend([f'SetOutPath "$INSTDIR{directory}"',f'File "dist/cqdslight/{name}"'])
    uninstall.append(f'Delete "$INSTDIR\\{winname}"')
(build/'install.nsh').write_text('\n'.join(install)+'\n')
(build/'uninstall.nsh').write_text('\n'.join(uninstall)+'\n')
with zipfile.ZipFile(dist/'cqdslight-1.0.0-windows-x64-portable.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
    for name in items:
        z.write(package/name,'cqdslight/'+name)
run('makensis','-V2','setup.nsi')
