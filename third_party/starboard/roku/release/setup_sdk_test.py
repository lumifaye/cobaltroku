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

"""Exercise SDK provisioning with test files, not with vendor binaries."""

import hashlib
import io
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile
import unittest
from unittest import mock

import setup_sdk

URL = 'https://example.invalid/roku.tar.gz?signature=not-a-real-signature'
FIXTURE = b'sdk archive fixture'
SHA256 = hashlib.sha256(FIXTURE).hexdigest()


class SetupSdkTest(unittest.TestCase):

  def setUp(self):
    workspace = tempfile.TemporaryDirectory()
    self.addCleanup(workspace.cleanup)
    self.root = Path(workspace.name)
    self.archive = self.root / 'sdk.tar.gz'
    self.bundle = self.root / 'bundle'

  @mock.patch.object(subprocess, 'run')
  def test_reject_http_or_missing_digest_before_download(self, curl):
    for url, checksum in (('', SHA256), ('http://example.invalid', SHA256), (URL, '')):
      with self.subTest(url=url, checksum=checksum):
        with self.assertRaises(ValueError):
          setup_sdk.download_sdk(url, checksum, self.archive)
    curl.assert_not_called()

  @mock.patch.object(subprocess, 'run')
  def test_verify_download_checksum(self, curl):
    self.archive.write_bytes(FIXTURE)
    curl.return_value.returncode = 0
    setup_sdk.download_sdk(URL, SHA256.upper(), self.archive)
    argv = curl.call_args.args[0]
    self.assertEqual(argv[argv.index('--proto') + 1], '=https')
    self.assertEqual(argv[argv.index('--proto-redir') + 1], '=https')
    self.assertEqual(curl.call_args.kwargs['stderr'], subprocess.DEVNULL)
    with self.assertRaisesRegex(ValueError, 'checksum mismatch'):
      setup_sdk.download_sdk(URL, '0' * 64, self.archive)

  @mock.patch.object(subprocess, 'run')
  def test_failed_download_does_not_log_url(self, curl):
    curl.return_value.returncode = 22
    with self.assertRaisesRegex(ValueError, 'SDK download failed') as error:
      setup_sdk.download_sdk(URL, SHA256, self.archive)
    self.assertNotIn(URL, str(error.exception))

  def test_invalid_sdk_fails_before_export(self):
    env_file = self.root / 'env'
    env = {'RUNNER_TEMP': str(self.root), 'GITHUB_ENV': str(env_file),
           'ROKU_SDK_URL': URL, 'ROKU_SDK_SHA256': SHA256}
    with mock.patch.dict(os.environ, env, clear=True), \
         mock.patch.object(setup_sdk, 'download_sdk', side_effect=ValueError('checksum mismatch')), \
         mock.patch.object(setup_sdk, 'unpack_sdk') as unpack:
      with self.assertRaisesRegex(SystemExit, 'checksum mismatch'):
        setup_sdk.main()
    self.assertFalse(env_file.exists())
    self.assertEqual(list(self.root.iterdir()), [])
    unpack.assert_not_called()

  @unittest.skipUnless(hasattr(tarfile, 'data_filter'), 'requires safe tar filter')
  def test_unpack_keeps_executable_mode_and_relative_symlinks(self):
    with tarfile.open(self.archive, 'w:gz') as archive:
      binary = tarfile.TarInfo('sdk/bin/clang')
      binary.mode = 0o755
      binary.size = len(FIXTURE)
      archive.addfile(binary, io.BytesIO(FIXTURE))
      link = tarfile.TarInfo('sdk/bin/clang++')
      link.type = tarfile.SYMTYPE
      link.linkname = 'clang'
      archive.addfile(link)
    setup_sdk.unpack_sdk(self.archive, self.bundle)
    self.assertEqual((self.bundle / 'sdk/bin/clang++').read_bytes(), FIXTURE)
    self.assertTrue(os.access(self.bundle / 'sdk/bin/clang', os.X_OK))

  @unittest.skipUnless(hasattr(tarfile, 'data_filter'), 'requires safe tar filter')
  def test_reject_tar_paths_and_symlinks_outside_bundle(self):
    for member in ('../outside', 'escape'):
      with self.subTest(member=member):
        with tarfile.open(self.archive, 'w:gz') as archive:
          entry = tarfile.TarInfo(member)
          if member == 'escape':
            entry.type = tarfile.SYMTYPE
            entry.linkname = '../outside'
          archive.addfile(entry)
        dest = self.root / f'bundle-{member.replace("/", "_")}'
        with self.assertRaises(tarfile.FilterError):
          setup_sdk.unpack_sdk(self.archive, dest)
        self.assertFalse((self.root / 'outside').exists())

  def test_require_sdk_tools_and_use_bundle_paths(self):
    binaries = self.bundle / 'sdk/bin'
    binaries.mkdir(parents=True)
    with self.assertRaisesRegex(ValueError, 'mksquashfs_roku'):
      setup_sdk.sdk_environment(self.bundle)
    for name in ('mksquashfs_roku', 'clang', 'clang++', 'llvm-ar', 'llvm-readelf',
                 'llvm-nm', 'unsquashfs'):
      tool = binaries / name
      tool.write_bytes(FIXTURE)
      tool.chmod(0o755)
    (self.bundle / 'pack-args.json').write_text('[\n"{stage}",\n"{image}"\n]', encoding='utf-8')
    (self.bundle / 'runtime').mkdir()
    values = setup_sdk.sdk_environment(self.bundle)
    self.assertEqual(values['ROKU_SDK_ROOT'], str(self.bundle / 'sdk'))
    self.assertEqual(values['ROKU_SYSROOT'], str(self.bundle / 'sysroot'))
    self.assertEqual(values['ROKU_IDK_PACK_ARGS'], '["{stage}", "{image}"]')
    self.assertEqual(values['ROKU_IDK_UNSQUASHFS'], str(binaries / 'unsquashfs'))
    self.assertEqual(values['ROKU_RUNTIME_LIB_DIR'], str(self.bundle / 'runtime'))


if __name__ == '__main__':
  unittest.main()
