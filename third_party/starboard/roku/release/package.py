#!/usr/bin/env python3
# Copyright 2026 The Cobalt Authors. All Rights Reserved.
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""Stage and verify a native Cobalt Roku IDK release; never emit a fallback ZIP."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
IMAGE_NAME = 'cobalt-roku-arm64.squashfs.bin'
TAG = re.compile(r'v([0-9]+)\.([0-9]+)\.([0-9]+)(?:[-+][A-Za-z0-9][A-Za-z0-9.+-]*)?')
SONAME = re.compile(r'[A-Za-z0-9_+.-]+\.so(?:\.[A-Za-z0-9_+.-]+)?')
ASSETS = ('icon-hd.png', 'icon-sd.png', 'splash-hd.png', 'splash-sd.png')
LICENSES = ('licenses_cobalt.txt', 'licenses_cobalt.spdx')


def require_file(path):
  if not path.is_file() or not path.stat().st_size:
    raise ValueError(f'Missing or empty file: {path}')
  return path


def require_directory(name, *, optional=False):
  value = os.environ.get(name)
  if not value and optional:
    return None
  if not value:
    raise ValueError(f'Set {name} on the Roku IDK build runner.')
  path = Path(value)
  if not path.is_absolute() or not path.is_dir():
    raise ValueError(f'{name} must point to an existing absolute directory: {path}')
  return path


def executable(path):
  require_file(path)
  if not os.access(path, os.X_OK):
    raise ValueError(f'Not executable: {path}')
  return path


def sdk_settings():
  sdk = require_directory('ROKU_SDK_ROOT')
  packer = executable(sdk / 'bin/mksquashfs_roku')
  # Preserve the invocation in the installed SDK's sample makefiles. This
  # setting is argv, not a shell command, and always uses Roku's packer.
  raw_args = os.environ.get('ROKU_IDK_PACK_ARGS', 'null')
  args = json.loads(raw_args)
  if (not isinstance(args, list) or not all(isinstance(i, str) for i in args)
      or any(sum(i.count(key) for i in args) != 1 for key in ('{stage}', '{image}'))):
    raise ValueError('Set ROKU_IDK_PACK_ARGS to a JSON argv array from the SDK '
                     'sample recipe with one {stage} and one {image}.')
  unpacker = shutil.which(os.environ.get('ROKU_IDK_UNSQUASHFS', 'unsquashfs'))
  if not unpacker:
    raise ValueError('Install a compatible unsquashfs or set ROKU_IDK_UNSQUASHFS.')
  if not shutil.which('readelf'):
    raise ValueError('Install GNU readelf (binutils) on the build runner.')
  firmware_file = os.environ.get('ROKU_FIRMWARE_LIBS_FILE')
  if not firmware_file or not Path(firmware_file).is_absolute():
    raise ValueError('Set ROKU_FIRMWARE_LIBS_FILE to an absolute file of SDK '
                     'firmware-provided library names.')
  firmware = {
      line.split('#', 1)[0].strip()
      for line in require_file(Path(firmware_file)).read_text(encoding='utf-8').splitlines()
  } - {''}
  if not firmware or any(not SONAME.fullmatch(name) for name in firmware):
    raise ValueError('List only firmware-provided ELF library names, one per line.')
  return (packer, args, unpacker, firmware,
          require_directory('ROKU_RUNTIME_LIB_DIR', optional=True))


def elf_info(path, *, application=False):
  require_file(path)
  listing = subprocess.check_output(
      ['readelf', '--wide', '--file-header', '--program-headers', '--dynamic', path],
      text=True, env={**os.environ, 'LC_ALL': 'C'})
  elf_type = 'EXEC|DYN' if application else 'DYN'
  if not all(re.search(pattern, listing, re.MULTILINE) for pattern in (
      r'^\s*Class:\s+ELF64\s*$', r'^\s*Machine:\s+AArch64\s*$',
      r'^\s*Data:.*little endian', rf'^\s*Type:\s+(?:{elf_type})\b')):
    raise ValueError(f'Not a compatible ARM64 ELF: {path}')
  if application:
    entry = re.search(r'Entry point address:\s*(0x[0-9a-fA-F]+)', listing)
    if (not entry or not int(entry[1], 16) or
        not re.search(r'^\s*INTERP\s', listing, re.MULTILINE)):
      raise ValueError(f'Not a dynamically linked ELF executable: {path}')
    rpath = re.findall(r'\(RPATH\).*\[([^\]]+)\]', listing)
    if not any('$ORIGIN' in paths.split(':') for paths in rpath):
      raise ValueError(f'{path} needs transitive $ORIGIN RPATH for the IDK package.')
  needed = re.findall(r'\(NEEDED\).*\[([^\]]+)\]', listing)
  if any(not SONAME.fullmatch(name) for name in needed):
    raise ValueError(f'{path} has an invalid library dependency: {needed}')
  return needed


def copy_file(src, dest):
  dest.parent.mkdir(parents=True, exist_ok=True)
  shutil.copy2(require_file(src), dest)


def stage_native(build, stage, firmware, runtime_dir):
  cobalt = executable(build / 'cobalt')
  needed = elf_info(cobalt, application=True)
  starboard = [name for name in needed if name.startswith('libstarboard.so.')]
  if len(starboard) != 1:
    raise ValueError('Cobalt must link to its built, versioned libstarboard.')
  starboard = starboard[0]
  built_starboard = require_file(build / 'starboard' / starboard)
  copy_file(cobalt, stage / 'cobalt')

  def find(name):
    for directory in (build, build / 'starboard', runtime_dir):
      if directory is not None and (directory / name).is_file():
        return directory / name
    return None

  # These are dlopen() dependencies, so readelf cannot discover them from the
  # application's link table. Match the bundled FFmpeg header specializations.
  for codec, util in ((61, 59), (60, 58), (59, 57), (58, 56), (57, 55), (56, 54), (54, 52)):
    ffmpeg = [f'libavcodec.so.{codec}', f'libavformat.so.{codec}', f'libavutil.so.{util}']
    if all(name in firmware or find(name) for name in ffmpeg):
      needed.extend(ffmpeg)
      break
  else:
    raise ValueError('Missing a matched ARM64 FFmpeg libavcodec/libavformat/libavutil '
                     'set for the Starboard decoder. See the runner setup.')
  if find('libde265.so'):
    needed.append('libde265.so')

  seen = set()
  packaged_sdk_runtime = False
  while needed:
    name = needed.pop()
    if name in seen or (name != starboard and name in firmware):
      continue
    seen.add(name)
    lib = built_starboard if name == starboard else find(name)
    if not lib:
      raise ValueError(f'Missing ARM64 runtime library {name}; supply it in '
                       'ROKU_RUNTIME_LIB_DIR or declare it if supplied by firmware.')
    needed.extend(elf_info(lib))
    copy_file(lib, stage / name)
    packaged_sdk_runtime |= runtime_dir is not None and lib.parent == runtime_dir
  return packaged_sdk_runtime


def stage_data(build, stage, version):
  channel = HERE / 'channel'
  for asset in ASSETS:
    copy_file(channel / 'images' / asset, stage / 'images' / asset)
  copy_file(channel / 'source/main.brs', stage / 'source/main.brs')
  manifest = require_file(channel / 'manifest').read_text(encoding='utf-8')
  for field, number in zip(('MAJOR', 'MINOR', 'BUILD'), version):
    manifest = manifest.replace(f'@{field}@', str(int(number)))
  (stage / 'manifest').write_text(manifest, encoding='utf-8')
  copy_file(build / 'cobalt_shell.pak', stage / 'cobalt_shell.pak')

  fonts_xml = require_file(build / 'fonts/fonts.xml')
  fonts = {(font.text or '').strip() for font in ET.parse(fonts_xml).iter('font')}
  if not fonts or any(not name or name in ('.', '..') or '/' in name for name in fonts):
    raise ValueError(f'{fonts_xml} must list local font files.')
  copy_file(fonts_xml, stage / 'fonts/fonts.xml')
  for name in sorted(fonts):
    copy_file(build / 'fonts' / name, stage / 'fonts' / name)

  certs = sorted((ROOT / 'starboard/content/ssl/certs').glob('*.0'))
  if not certs:
    raise ValueError('Missing pinned Starboard certificate set in the checkout.')
  for cert in certs:
    built_cert = require_file(build / 'ssl/certs' / cert.name)
    if built_cert.read_bytes() != cert.read_bytes():
      raise ValueError(f'Certificate does not match the built revision: {built_cert}')
    copy_file(built_cert, stage / 'ssl/certs' / cert.name)


def payload_hashes(root):
  hashes = {}
  for path in root.rglob('*'):
    if path.is_symlink() or not (path.is_file() or path.is_dir()):
      raise ValueError(f'Unexpected non-regular IDK payload entry: {path}')
    if path.is_file():
      digest = hashlib.sha256()
      with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
          digest.update(block)
      hashes[path.relative_to(root)] = digest.digest()
  return hashes


def make_image(stage, image, packer, args, unpacker):
  expected = payload_hashes(stage)
  print('Building IDK image with the Roku SDK packer.', flush=True)
  pack_args = [i.replace('{stage}', str(stage)).replace('{image}', str(image)) for i in args]
  subprocess.run([packer, *pack_args], check=True)
  with require_file(image).open('rb') as stream:
    if stream.read(4) != b'hsqs':
      raise ValueError('The Roku SDK did not create a SquashFS image.')
  extracted = image.parent / 'verify'
  subprocess.run([unpacker, '-no-progress', '-d', extracted, image], check=True)
  if payload_hashes(extracted) != expected:
    raise ValueError('SDK image contents differ from the validated Cobalt payload.')
  executable(extracted / 'cobalt')


def package(build, output, tag):
  version = TAG.fullmatch(tag)
  if not version:
    raise ValueError('Use a version tag like v0.1.0 or v0.1.0-rc.1.')
  if output.exists():
    raise ValueError(f'Refusing to overwrite an existing release ZIP: {output}')
  packer, args, unpacker, firmware, runtime_dir = sdk_settings()
  output.parent.mkdir(parents=True, exist_ok=True)
  with tempfile.TemporaryDirectory(prefix='cobalt-roku-', dir=output.parent) as tmp:
    temp = Path(tmp)
    stage = temp / 'channel'
    stage.mkdir()
    has_extra_runtime = stage_native(build, stage, firmware, runtime_dir)
    stage_data(build, stage, version.groups())
    license_files = [require_file(build / 'gen' / name) for name in LICENSES]
    if has_extra_runtime:
      license_files.append(require_file(runtime_dir / 'runtime-notices.txt'))
    image = temp / IMAGE_NAME
    make_image(stage, image, packer, args, unpacker)
    zip_path = temp / output.name
    # SquashFS is already compressed. Store it without recompressing it.
    with zipfile.ZipFile(zip_path, 'w') as archive:
      archive.write(image, IMAGE_NAME)
      archive.write(require_file(HERE / 'INSTALL.md'), 'INSTALL.md')
      for notices in license_files:
        archive.write(notices, notices.name)
    zip_path.replace(output)
  print(f'Validated Roku release ZIP: {output}')


def main():
  parser = argparse.ArgumentParser(description=__doc__)
  commands = parser.add_subparsers(dest='command', required=True)
  commands.add_parser('check-sdk', help='Check release runner provisioning.')
  build_package = commands.add_parser('package', help='Package a fresh Cobalt build.')
  build_package.add_argument('--build-dir', type=Path, required=True)
  build_package.add_argument('--output', type=Path, required=True)
  build_package.add_argument('--tag', required=True)
  args = parser.parse_args()
  try:
    if args.command == 'check-sdk':
      sdk_settings()
      require_directory('ROKU_SYSROOT')
    else:
      package(args.build_dir.resolve(), args.output.resolve(), args.tag)
  except (OSError, ValueError, ET.ParseError, subprocess.CalledProcessError) as error:
    sys.exit(f'Roku release blocked: {error}')


if __name__ == '__main__':
  main()
