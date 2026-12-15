# SPDX-License-Identifier: AGPL-3.0-only
"""Build a native NoRef player and in-process editor. Never publish from here."""
from pathlib import Path
import argparse, hashlib, io, json, os, platform, re, subprocess, tarfile, tempfile, zipfile

ROOT = Path(__file__).resolve().parents[2]
NAME = 'NoRef'
REPO = 'ayaori-noref'
SDK_REPO = 'Nyan33/ayaori-plugin-sdk'
# Replace only after SDK 2.2 has an immutable publicly fetchable commit.
# This is deliberately separate from v1.0.0 recovery's original SDK pin.
SDK_REV = '12a94ca7a45fdad83fcd5638ef783a53709d3899'

def source_notice(commit,sdk):
    return (f'NoRef: AGPL-3.0-only; see LICENSE.\n'
            f'Corresponding source: https://github.com/Nyan33/ayaori-noref/archive/{commit}.zip\n'
            f'Unmodified SDK source: https://github.com/Nyan33/ayaori-plugin-sdk/archive/{sdk}.zip\n').encode()

def exact(revision):
    if not revision or not re.fullmatch('[a-f0-9]{40}',revision):
        raise SystemExit('NoRef release locked: set the verified public SDK 2.2 commit in build.py')
    return revision

def run(*args, **kw):
    subprocess.run([str(x) for x in args], check=True, **kw)

def git(*args, cwd=ROOT):
    return subprocess.check_output(['git', *args], cwd=cwd).decode().strip()

def archive_tree(z, checkout, prefix):
    raw = subprocess.check_output(['git','-c','core.autocrlf='+str(platform.system()=='Windows').lower(),
                                   'archive','HEAD'], cwd=checkout)
    with tarfile.open(fileobj=io.BytesIO(raw)) as t:
        for member in t:
            if member.isfile():
                if member.name.lower().endswith(('.noref','.nrb','.wav','.aypreset')):
                    raise SystemExit('Unexpected audio, recording or preset in source')
                z.writestr(prefix+'/'+member.name, t.extractfile(member).read())

def descriptor(path):
    raw=path.read_bytes()
    obj=json.loads(raw)
    canonical=(json.dumps(obj,separators=(',',':'))+'\n').encode()
    if raw.replace(b'\r\n',b'\n')!=canonical:
        raise SystemExit('Noncanonical package descriptor: '+path.name)
    if raw!=canonical:path.write_bytes(canonical)
    return obj

def package_release(output,package,entries,sdk,metadata):
    version,head,revision=(metadata[k] for k in ('plugin_version','commit','sdk_commit'))
    with zipfile.ZipFile(output,'x',zipfile.ZIP_DEFLATED,allowZip64=False) as z:
        for path in sorted(entries):z.write(path,path.relative_to(package.parent))
        z.write(package.with_suffix('.ayplug.sha256'),NAME+'.ayplug.sha256')
        z.writestr('BUILD.json',json.dumps(metadata,indent=2)+'\n')
        if version in ('1.0.0','1.1.0'):
            archive_tree(z,ROOT,'Source/'+REPO)
            archive_tree(z,sdk,'Source/ayaori-plugin-sdk')
            instruction='Corresponding source and license notices are in Source/.'
        else:
            z.writestr(NAME+'.ayplug/LICENSE',(ROOT/'LICENSE').read_bytes())
            z.writestr(NAME+'.ayplug/LICENSES/GPL-3.0-only.txt',(sdk/'LICENSE').read_bytes())
            z.writestr(NAME+'.ayplug/NOTICE',source_notice(head,revision))
            instruction='See NoRef.ayplug/NOTICE for exact corresponding source downloads.'
        z.writestr('INSTALL.txt',
            'Extract the ZIP. Keep NoRef.ayplug intact.\n'
            'Use Ayaori Studio with bank support (SDK 2.2) and compatible Qt 6.8.\n'
            'Approve the processor and editor separately, after verifying their source.\n'
            'This is not VST. Record only your own or authorized takes.\n'
            'Apply A or Apply B updates playback. Save .noref separately for editing.\n'
            +instruction+'\n')
    output.with_name(output.name+'.sha256').write_text(hashlib.sha256(output.read_bytes()).hexdigest()+'  '+output.name+'\n')

def probe_packaged(output,build,executable,digest):
    # Reuse the canonical build drive. Windows runners can expose the system
    # temp directory through an 8.3 alias which the SDK correctly rejects.
    with tempfile.TemporaryDirectory(prefix='noref-probe-',dir=build.resolve(strict=True)) as work:
        with zipfile.ZipFile(output) as z:
            z.extractall(work)
        run(executable,'probe',Path(work)/(NAME+'.ayplug'),digest)

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--target',choices=['linux-x86_64','windows-x86_64'])
    parser.add_argument('--ci-sdk-pin',action='store_true',help='Only print the approved SDK revision for checkout')
    parser.add_argument('--local-sdk',metavar='COMMIT',help='Offline verification only; never accepted in CI')
    a=parser.parse_args()
    if a.ci_sdk_pin:
        print('revision='+exact(SDK_REV));return
    if not a.target:parser.error('expected --target')
    if a.local_sdk is not None and (os.getenv('GITHUB_ACTIONS') or os.getenv('CI')):
        raise SystemExit('Local SDK overrides disabled in CI')
    revision=exact(SDK_REV if a.local_sdk is None else a.local_sdk)
    os.chdir(ROOT)
    windows=platform.system()=='Windows'
    expected='windows-x86_64' if windows else 'linux-x86_64'
    if a.target!=expected or platform.system() not in ('Windows','Linux') or platform.machine().lower() not in ('x86_64','amd64'):
        raise SystemExit('Native x86-64 build required; no relabelled binaries')
    sdk=ROOT/'.dependencies/sdk'
    if not (sdk/'.git').exists() or git('rev-parse','HEAD',cwd=sdk)!=revision:
        raise SystemExit('Wrong SDK revision')
    for checkout in (sdk,ROOT):
        if git('status','--porcelain','--untracked-files=no',cwd=checkout):
            raise SystemExit('Use a clean checkout: '+checkout.name)
    build=ROOT/'build'; install=ROOT/'.dependencies/sdk-prefix'
    args=['-A','x64'] if windows else []
    config=['-DCMAKE_BUILD_TYPE=Release', '-DBUILD_TESTING=ON']
    jobs=os.getenv('CMAKE_BUILD_PARALLEL_LEVEL') or '3'
    run('cmake','-S',sdk,'-B',ROOT/'.dependencies/sdk-build',*args,
        '-DCMAKE_BUILD_TYPE=Release','-DBUILD_TESTING=OFF','-DAY_BUILD_EXAMPLES=OFF',
        '-DCMAKE_INSTALL_PREFIX='+str(install))
    run('cmake','--build',ROOT/'.dependencies/sdk-build','--config','Release','--parallel',jobs)
    run('cmake','--install',ROOT/'.dependencies/sdk-build','--config','Release')
    qt=ROOT/'.dependencies/Qt'/('6.8.3/msvc2022_64' if windows else '6.8.2/gcc_64')
    if not (qt/'lib/cmake/Qt6/Qt6Config.cmake').is_file():raise SystemExit('Missing pinned Qt kit')
    if windows:
        os.environ['PATH']=str(qt/'bin')+os.pathsep+os.environ['PATH']
        os.environ['QT_QPA_FONTDIR']=str(Path(os.environ['SystemRoot'])/'Fonts')
    else:
        os.environ['LD_LIBRARY_PATH']=str(qt/'lib')+os.pathsep+os.getenv('LD_LIBRARY_PATH','')
    run('cmake','-S','.', '-B',build,*args,*config,'-DNOREF_PLUGIN=ON',
        '-DAyaoriSDK_DIR='+str(install/'lib/cmake/AyaoriSDK'),
        '-DNOREF_EDITOR=ON','-DNOREF_EMBEDDED=ON','-DCMAKE_PREFIX_PATH='+str(qt))
    run('cmake','--build',build,'--config','Release','--parallel',jobs)
    package_root=build/'plugin'
    if windows:package_root=package_root/'Release'
    package=package_root/(NAME+'.ayplug')
    suffix='.dll' if windows else '.so'
    module=NAME+suffix; editor=NAME+'Window'+suffix
    entries=list(package.iterdir())
    required={'manifest.json','editor.json',module,editor}
    if {entry.name for entry in entries}!=required or any(p.is_symlink() or not p.is_file() for p in entries):
        raise SystemExit('Expected exactly a native player, editor and their descriptors')
    manifest=descriptor(package/'manifest.json')
    companion=descriptor(package/'editor.json')
    actual=hashlib.sha256((package/module).read_bytes()).hexdigest()
    editor_pin=hashlib.sha256((package/editor).read_bytes()).hexdigest()
    if manifest['target']!=a.target or manifest['module']!=module or manifest['sha256']!=actual:
        raise SystemExit('Target or module digest mismatch')
    if package.with_suffix('.ayplug.sha256').read_text().strip()!=actual:
        raise SystemExit('External build pin mismatch')
    if companion!={'format':'ayeditor','abi':1,'id':'org.ayaori.noref','backend':'qt6-widgets',
                   'processorSha256':actual,'module':editor,'sha256':editor_pin}:
        raise SystemExit('Invalid embedded editor or processor binding')
    run('ctest','--test-dir',build,'-C','Release','--output-on-failure','--no-tests=error')
    run(install/'bin'/('ayplug.exe' if windows else 'ayplug'),'probe',package,actual)
    head=git('rev-parse','HEAD')
    version=re.search(r'project\('+re.escape(NAME)+r' VERSION ([0-9]+\.[0-9]+\.[0-9]+) LANGUAGES',
                      (ROOT/'CMakeLists.txt').read_text()).group(1)
    if manifest['version']!=version:raise SystemExit('Package version mismatch')
    dist=ROOT/'dist'/head;dist.mkdir(parents=True,exist_ok=True)
    output=dist/f'{NAME}-{version}-{a.target}.ayplug.zip'
    metadata={'plugin':NAME,'plugin_version':version,'commit':head,'sdk_repository':SDK_REPO,
              'sdk_commit':revision,'target':a.target,'module_sha256':actual,
              'editor_sha256':editor_pin,'abi':manifest['abi'],'tests':'passed'}
    package_release(output,package,entries,sdk,metadata)
    probe_packaged(output,build,install/'bin'/('ayplug.exe' if windows else 'ayplug'),actual)
    print(json.dumps(metadata,indent=2))
if __name__=='__main__':main()
