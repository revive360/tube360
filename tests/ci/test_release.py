"""Exercise release input rejection and relocated real linker input replay."""
import importlib.util
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]

def module(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / 'tools/ci' / (name + '.py'))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod

class ReleaseTests(unittest.TestCase):
    def test_immutable_image_only(self):
        mod = module('metadata')
        image = 'ghcr.io/revive360/devkit@sha256:' + 'a' * 64
        self.assertEqual(mod.image_reference(image + '\n'), image)
        for invalid in ('ghcr.io/revive360/devkit:latest', image + '\nother', image.replace('revive360', 'other'), 'pending'):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                mod.image_reference(invalid)

    def test_tags_and_branch_proof(self):
        mod = module('metadata')
        self.assertEqual(mod.release_metadata('refs/tags/v0.3.3-rc.1', '123'), {'version':'0.3.3-rc.1', 'tag':'v0.3.3-rc.1', 'draft':'true'})
        self.assertEqual(mod.release_metadata('refs/heads/f55-ci-release', '123')['draft'], 'false')
        for ref, run in [('refs/tags/vbad', '123'), ('refs/tags/v0.3.3\ninjected=true', '123'), ('refs/heads/main','abc')]:
            with self.assertRaises(ValueError):
                mod.release_metadata(ref, run)

    def test_relink_after_original_inputs_moved(self):
        mod = module('source-kit')
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            build, kit = root / 'original space', root / 'kit'
            build.mkdir(); kit.mkdir()
            (build / 'main.c').write_text('int main(void) { return 0; }\n')
            subprocess.run(['cc', '-c', 'main.c', '-o', 'main.o'], cwd=build, check=True)
            command = mod.collect_link('cc main.o -o app', build, kit)
            shutil.rmtree(build)
            subprocess.run(command, cwd=kit, check=True)
            self.assertEqual(subprocess.run([str(kit / 'app.elf')]).returncode, 0)

    def test_replacement_ffmpeg_archive_changes_relinked_program(self):
        mod = module('source-kit')
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            build, kit = root / 'build', root / 'kit'
            build.mkdir(); kit.mkdir()
            (build / 'main.c').write_text('int answer(void); int main(void) { return answer(); }\n')
            (build / 'answer.c').write_text('int answer(void) { return 0; }\n')
            subprocess.run(['cc', '-c', 'main.c', 'answer.c'], cwd=build, check=True)
            subprocess.run(['ar', 'rcs', 'libavcodec.a', 'answer.o'], cwd=build, check=True)
            command = mod.collect_link('cc main.o libavcodec.a -o app', build, kit)
            shutil.rmtree(build)
            subprocess.run(command, cwd=kit, check=True)
            self.assertEqual(subprocess.run([str(kit / 'app.elf')]).returncode, 0)
            (kit / 'answer.c').write_text('int answer(void) { return 7; }\n')
            subprocess.run(['cc', '-c', 'answer.c', '-o', 'answer.o'], cwd=kit, check=True)
            subprocess.run(['ar', 'rcs', 'ffmpeg-lib/libavcodec.a', 'answer.o'], cwd=kit, check=True)
            subprocess.run(command, cwd=kit, check=True)
            self.assertEqual(subprocess.run([str(kit / 'app.elf')]).returncode, 7)

    def test_project_code_is_combined_without_internal_symbols(self):
        mod = module('source-kit')
        mod.toolchain = lambda name: name  # binutils do host: o contrato (ld -r, nm, objcopy) é o mesmo do xsdk
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            build, kit = root / 'build', root / 'kit'
            build.mkdir(); kit.mkdir()
            (build / 'main.c').write_text('int core_secret(void); int exported_to_lib(void); int main(void) { return core_secret() + exported_to_lib(); }\n')
            (build / 'core.c').write_text('int core_helper(void) { return 0; }\nint core_secret(void) { return core_helper(); }\nint exported_to_lib(void) { return 0; }\n')
            (build / 'lib.c').write_text('int exported_to_lib(void); int library_call(void) { return exported_to_lib(); }\n')
            subprocess.run(['cc', '-g', '-c', 'main.c', 'core.c', 'lib.c'], cwd=build, check=True)
            subprocess.run(['ar', 'rcs', 'libtube360-yt.a', 'core.o'], cwd=build, check=True)
            subprocess.run(['ar', 'rcs', 'libavcodec.a', 'lib.o'], cwd=build, check=True)
            app = []
            command = mod.collect_link('cc main.o libtube360-yt.a libavcodec.a -o app', build, kit, app)
            self.assertEqual(len(app), 2)
            rebuilt, exported = mod.combine_app(command, app, kit, 'app')
            self.assertEqual(rebuilt[1], 'app-app.o')
            self.assertEqual(exported, 2)  # main e exported_to_lib; core_secret e core_helper deixam de ser visíveis
            symbols = subprocess.run(['nm', str(kit / 'app-app.o')], check=True, stdout=subprocess.PIPE, text=True).stdout
            self.assertNotIn('core_secret', symbols)
            self.assertNotIn('core_helper', symbols)
            self.assertFalse(list(kit.glob('inputs/*libtube360-yt.a')), 'original archive must not stay in the kit')
            shutil.rmtree(build)
            subprocess.run(rebuilt, cwd=kit, check=True)
            self.assertEqual(subprocess.run([str(kit / 'app.elf')]).returncode, 0)

    def test_section_names_do_not_carry_function_names(self):
        mod = module('source-kit')
        mod.toolchain = lambda name: name
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            build, kit = root / 'build', root / 'kit'
            build.mkdir(); kit.mkdir()
            (build / 'main.cpp').write_text('namespace yt { struct Transport { int cancel(); }; } int main() { yt::Transport t; return t.cancel(); }\n')
            (build / 'core.cpp').write_text('namespace yt { struct Transport { int cancel(); }; int Transport::cancel() { return 0; } '
                                            'static const char* secretName() { return "x"; } int other() { return secretName()[0]; } }\n')
            subprocess.run(['c++', '-ffunction-sections', '-fdata-sections', '-c', 'main.cpp', 'core.cpp'], cwd=build, check=True)
            subprocess.run(['ar', 'rcs', 'libtube360-yt.a', 'core.o'], cwd=build, check=True)
            app = []
            command = mod.collect_link('c++ main.o libtube360-yt.a -o app', build, kit, app)
            before = subprocess.run(['objdump', '-h', str(kit / app[1])], check=True, stdout=subprocess.PIPE, text=True).stdout
            self.assertIn('_ZN2yt', before)
            rebuilt, _ = mod.combine_app(command, app, kit, 'app')
            sections = subprocess.run(['objdump', '-h', str(kit / 'app-app.o')], check=True, stdout=subprocess.PIPE, text=True).stdout
            self.assertEqual(sections.count('_ZN2yt') + sections.count('_ZN7updates'), 0)
            subprocess.run(rebuilt, cwd=kit, check=True)
            self.assertEqual(subprocess.run([str(kit / 'app.elf')]).returncode, 0)

    def test_unknown_absolute_linker_input_fails(self):
        mod = module('source-kit')
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaises(ValueError):
                mod.collect_link('cc /does-not-exist/input.a -o app', Path(folder), Path(folder))
