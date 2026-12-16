Android
========

To build the `ARM64 Kivy example <https://github.com/Neizvestnyj/stl-to-obj/tree/master/examples/kivy_example>`_
on Linux, install the `Buildozer prerequisites <https://buildozer.readthedocs.io/en/latest/installation.html>`_.
Run these commands from the repository root.

.. code-block:: sh

   repo_root="$PWD"
   cd examples/kivy_example
   android_build_dir="$(mktemp -d)"
   P4A_stl2obj_DIR="$repo_root" BUILDOZER_BUILD_DIR="$android_build_dir" \
     uvx --python 3.12 --from buildozer==1.6.0 buildozer android debug

``P4A_stl2obj_DIR`` tells the `recipe <https://github.com/Neizvestnyj/stl-to-obj/tree/master/recipes/android/stl2obj>`_
to use your checkout. Without it, the recipe downloads ``v1.0.0``. Use a
fresh build directory outside the checkout after changing native code.

The app creates ``sample.stl`` and ``sample.obj`` in its data directory
so you can try both conversions. The separate
`iOS recipe <https://github.com/Neizvestnyj/stl-to-obj/tree/master/recipes/ios/stl2obj>`_
is experimental.

SDK download failures
---------------------

Install ``platform-tools``, ``platforms;android-36`` and ``build-tools;36.0.0`` with the
`Android command-line tools <https://developer.android.com/tools/sdkmanager>`_.
Set ``android.sdk_path`` and ``android.skip_update = True`` in the example spec.
Buildozer 1.6.0 may need ``tools/bin/sdkmanager`` to point to
``cmdline-tools/latest/bin/sdkmanager`` under the SDK directory.
