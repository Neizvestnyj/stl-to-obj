from os import environ

from pythonforandroid.recipe import PyProjectRecipe


class Stl2ObjRecipe(PyProjectRecipe):
    version = "1.0.0"
    name = "stl2obj"
    url = "https://github.com/Neizvestnyj/stl-to-obj/archive/refs/tags/v{version}.tar.gz"
    need_stl_shared = True

    def check_prebuilt(self, arch, msg=""):
        if "P4A_stl2obj_DIR" in environ:
            return False
        return super().check_prebuilt(arch, msg)


recipe = Stl2ObjRecipe()
