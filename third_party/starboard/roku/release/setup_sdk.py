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

"""Install an authorized ARM64 Roku SDK bundle on a GitHub-hosted runner."""

import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile

import package


def download_sdk(url, sha256, archive):
  if not url.startswith('https://') or any(c.isspace() for c in url):
    raise ValueError('Set the ROKU_SDK_URL Actions secret to a private HTTPS download URL.')
  if not re.fullmatch(r'[0-9a-fA-F]{64}', sha256):
    raise ValueError('Set the ROKU_SDK_SHA256 Actions variable to the bundle checksum.')
  # The URL can contain a signature. Never show it or curl's diagnostics in CI.
  result = subprocess.run(
      ['curl', '--disable', '--silent', '--fail', '--location', '--globoff',
       '--proto', '=https', '--proto-redir', '=https', '--retry', '3',
       '--connect-timeout', '20', '--output', archive, '--', url],
      stderr=subprocess.DEVNULL, check=False)
  if result.returncode:
    raise ValueError(f'SDK download failed (curl exit {result.returncode}). '
                     'Check that ROKU_SDK_URL is reachable and has not expired.')
  with archive.open('rb') as stream:
    actual = hashlib.file_digest(stream, 'sha256').hexdigest()
  if actual != sha256.lower():
    raise ValueError('Roku SDK checksum mismatch; refusing to extract the bundle.')


def unpack_sdk(archive, bundle):
  # The data filter rejects escaping paths/symlinks and special files while
  # preserving executable modes and links within the SDK/sysroot.
  if not hasattr(tarfile, 'data_filter'):
    raise ValueError('SDK extraction requires Python with tarfile.data_filter (Ubuntu 24.04 or newer).')
  bundle.mkdir(mode=0o700)
  with tarfile.open(archive, mode='r:gz') as sdk_tar:
    sdk_tar.extractall(path=bundle, filter='data')


def sdk_environment(bundle):
  sdk = bundle / 'sdk'
  for tool in ('mksquashfs_roku', 'clang', 'clang++', 'llvm-ar', 'llvm-readelf', 'llvm-nm'):
    package.executable(sdk / 'bin' / tool)
  pack_args = package.require_file(bundle / 'pack-args.json')
  values = {
      'ROKU_SDK_ROOT': str(sdk),
      'ROKU_SYSROOT': str(bundle / 'sysroot'),
      'ROKU_IDK_PACK_ARGS': json.dumps(json.loads(pack_args.read_text(encoding='utf-8'))),
      'ROKU_FIRMWARE_LIBS_FILE': str(bundle / 'firmware-libs.txt'),
  }
  runtime = bundle / 'runtime'
  if runtime.exists():
    values['ROKU_RUNTIME_LIB_DIR'] = str(runtime)
  unpacker = sdk / 'bin/unsquashfs'
  if unpacker.exists():
    values['ROKU_IDK_UNSQUASHFS'] = str(package.executable(unpacker))
  return values


def main():
  work = Path(tempfile.mkdtemp(prefix='roku-sdk-', dir=os.environ['RUNNER_TEMP']))
  try:
    archive = work / 'sdk.tar.gz'
    download_sdk(os.environ.get('ROKU_SDK_URL', ''),
                 os.environ.get('ROKU_SDK_SHA256', ''), archive)
    bundle = work / 'bundle'
    unpack_sdk(archive, bundle)
    archive.unlink()
    values = sdk_environment(bundle)
    os.environ.update(values)
    package.sdk_settings()
    package.require_directory('ROKU_SYSROOT')
    with open(os.environ['GITHUB_ENV'], 'a', encoding='utf-8') as env_file:
      for name, value in values.items():
        env_file.write(f'{name}={value}\n')
  except (OSError, ValueError, tarfile.TarError) as error:
    shutil.rmtree(work)
    sys.exit(f'Roku SDK setup blocked: {error}')
  print('Verified Roku SDK bundle and configured the ARM64 toolchain.')


if __name__ == '__main__':
  main()
