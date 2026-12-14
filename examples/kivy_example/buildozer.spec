[app]
title = Stl-to-obj
package.name = stl2obj
package.domain = org.stl2obj
version = 0.1

source.dir = .
source.include_exts = py,glsl,txt

# Use pure-Python wheels for dependencies installed by p4a's host pip.
requirements = kivy, stl2obj,
    charset_normalizer@https://files.pythonhosted.org/packages/d2/0d/07ab8eb9b7015274353eac2add4067bde1ab1b51912bbae505392905eedd/charset_normalizer-3.5.3-py3-none-any.whl#sha256=96e268b0cbda016ac519513294fcd17032264085b600abaac58b93049477e132,
    chardet@https://files.pythonhosted.org/packages/cc/75/88a3eb36264375ff951bd2f9397c409727ab6aa6a18e1bd933851571d421/chardet-7.7.0-py3-none-any.whl#sha256=11cf9b719ea3675a2a7d8a3071bbe4d7ea24b26bfe39a51588d515ddd05cacad

orientation = all
fullscreen = 0

android.api = 36
android.ndk = 28c
android.archs = arm64-v8a
p4a.branch = v2026.05.09
p4a.local_recipes = ../../recipes/android

[buildozer]
# Keep this setting available for the BUILDOZER_BUILD_DIR override.
build_dir = ./.buildozer
