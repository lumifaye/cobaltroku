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

"""Tests of the release gates; no fixture here is a usable Roku image."""

import os
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest import mock
import zipfile

import package


class PackageTest(unittest.TestCase):

  def setUp(self):
    tmp = tempfile.TemporaryDirectory()
    self.addCleanup(tmp.cleanup)
    self.root = Path(tmp.name)
    self.build = self.root / 'build'
    self.stage = self.root / 'stage'
    self.stage.mkdir()

  def file(self, relative, text='test fixture'):
    path = self.root / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding='utf-8')
    return path

  def test_missing_sdk_does_not_leave_a_zip(self):
    output = self.root / 'release.zip'
    with mock.patch.dict(os.environ, clear=True):
      with self.assertRaisesRegex(ValueError, 'ROKU_SDK_ROOT'):
        package.package(self.build, output, 'v0.1.0')
    self.assertFalse(output.exists())

  def test_wrong_arch_is_rejected(self):
    elf = self.file('build/cobalt')
    with mock.patch.object(package.subprocess, 'check_output', return_value='''
      Class: ELF64
      Data: 2's complement, little endian
      Type: EXEC (Executable file)
      Machine: Advanced Micro Devices X86-64
    '''):
      with self.assertRaisesRegex(ValueError, 'ARM64 ELF'):
        package.elf_info(elf, application=True)

  def test_cobalt_requires_rpath(self):
    elf = self.file('build/cobalt')
    with mock.patch.object(package.subprocess, 'check_output', return_value='''
      Class: ELF64
      Data: 2's complement, little endian
      Type: DYN (Position-Independent Executable file)
      Machine: AArch64
      Entry point address: 0x2a8000
      INTERP 0xffffff
      0x000000000000001d (RUNPATH) Library runpath: [$ORIGIN]
    '''):
      with self.assertRaisesRegex(ValueError, 'transitive'):
        package.elf_info(elf, application=True)

  def test_built_starboard_is_required(self):
    self.file('build/cobalt').chmod(0o755)
    self.file('runtime/libstarboard.so.18')
    with mock.patch.object(package, 'elf_info', return_value=['libstarboard.so.18']):
      with self.assertRaisesRegex(ValueError, r'build/starboard/libstarboard\.so\.18'):
        package.stage_native(self.build, self.stage, set(), self.root / 'runtime')

  def test_transitive_libraries_are_required(self):
    self.file('build/cobalt').chmod(0o755)
    self.file('build/starboard/libstarboard.so.18')
    firmware = {'libavcodec.so.61', 'libavformat.so.61', 'libavutil.so.59'}
    with mock.patch.object(package, 'elf_info', side_effect=[
        ['libstarboard.so.18'], ['libexample.so.2']]):
      with self.assertRaisesRegex(ValueError, 'Missing ARM64 runtime library libexample'):
        package.stage_native(self.build, self.stage, firmware, None)

  def test_all_listed_fonts_are_required(self):
    self.file('build/cobalt_shell.pak')
    self.file('build/fonts/fonts.xml', '<familyset><font>Missing.woff2</font></familyset>')
    with self.assertRaisesRegex(ValueError, r'Missing\.woff2'):
      package.stage_data(self.build, self.stage, ('0', '1', '0'))

  def test_missing_certificate_is_rejected(self):
    self.file('build/cobalt_shell.pak')
    self.file('build/fonts/fonts.xml', '<familyset><font>Test.woff2</font></familyset>')
    self.file('build/fonts/Test.woff2')
    with self.assertRaisesRegex(ValueError, r'build/ssl/certs/'):
      package.stage_data(self.build, self.stage, ('0', '1', '0'))

  def test_image_must_contain_the_staged_files(self):
    (self.stage / 'cobalt').write_text('fixture', encoding='utf-8')
    self.file('stage/manifest')
    image = self.root / package.IMAGE_NAME

    def fake_tools(command, **_):
      if command[0] == 'pack':
        image.write_bytes(b'hsqs fixture')
      else:
        dest = Path(command[3])
        dest.mkdir()
        shutil.copy2(self.stage / 'manifest', dest / 'manifest')

    with mock.patch.object(package.subprocess, 'run', side_effect=fake_tools):
      with self.assertRaisesRegex(ValueError, 'contents differ'):
        package.make_image(self.stage, image, 'pack', ['{stage}', '{image}'], 'unpack')

  def test_failed_sdk_step_never_produces_a_release_zip(self):
    self.file('build/gen/licenses_cobalt.txt')
    self.file('build/gen/licenses_cobalt.spdx')
    output = self.root / 'release.zip'
    with mock.patch.object(package, 'sdk_settings', return_value=(None, None, None, set(), None)), \
         mock.patch.object(package, 'stage_native', return_value=False), \
         mock.patch.object(package, 'stage_data'), \
         mock.patch.object(package, 'make_image', side_effect=ValueError('failed packing')):
      with self.assertRaisesRegex(ValueError, 'failed packing'):
        package.package(self.build, output, 'v0.1.0')
    self.assertFalse(output.exists())

  def test_release_zip_wraps_image_and_install_instructions(self):
    self.file('build/gen/licenses_cobalt.txt')
    self.file('build/gen/licenses_cobalt.spdx')
    output = self.root / 'release.zip'
    with mock.patch.object(package, 'sdk_settings', return_value=(None, None, None, set(), None)), \
         mock.patch.object(package, 'stage_native', return_value=False), \
         mock.patch.object(package, 'stage_data'), \
         mock.patch.object(package, 'make_image') as make_image:
      make_image.side_effect = lambda _, image, *args: image.write_bytes(b'hsqs fixture')
      package.package(self.build, output, 'v0.1.0')
    with zipfile.ZipFile(output) as archive:
      self.assertEqual(set(archive.namelist()), {package.IMAGE_NAME, 'INSTALL.md', *package.LICENSES})
      self.assertIsNone(archive.testzip())


if __name__ == '__main__':
  unittest.main()
