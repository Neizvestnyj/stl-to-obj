from pathlib import Path
from threading import Thread

from kivy.app import App
from kivy.clock import mainthread
from kivy.lang.builder import Builder
from kivy.logger import Logger
from kivy.properties import BooleanProperty
from kivy.uix.modalview import ModalView

from render import Renderer
from stl2obj import Stl2Obj


SAMPLE_STL = """solid sample
  facet normal 0 0 1
    outer loop
      vertex -0.75 -0.5 0
      vertex 0.75 -0.5 0
      vertex 0 0.75 0
    endloop
  endfacet
endsolid sample
"""

SAMPLE_OBJ = """o sample
v -0.75 -0.5 0
v 0.75 -0.5 0
v 0 0.75 0
f 1 2 3
"""

KV = """
ScrollView:
    BoxLayout:
        orientation: 'vertical'
        size_hint_y: None
        height: self.minimum_height
        spacing: dp(8)
        padding: dp(16)

        Label:
            text: 'STL path'
            size_hint_y: None
            height: dp(24)
            text_size: self.size
            valign: 'middle'
        TextInput:
            id: field_stl
            text: 'sample.stl'
            multiline: False
            disabled: app.busy
            size_hint_y: None
            height: dp(44)

        Label:
            text: 'OBJ path'
            size_hint_y: None
            height: dp(24)
            text_size: self.size
            valign: 'middle'
        TextInput:
            id: field_obj
            text: 'sample.obj'
            multiline: False
            disabled: app.busy
            size_hint_y: None
            height: dp(44)

        BoxLayout:
            size_hint_y: None
            height: dp(48)
            spacing: dp(8)
            Button:
                text: 'STL to OBJ'
                disabled: app.busy
                on_release: app.convert('stl')
            Button:
                text: 'OBJ to STL'
                disabled: app.busy
                on_release: app.convert('obj')

        Button:
            text: 'Switch STL mode'
            disabled: app.busy
            size_hint_y: None
            height: dp(48)
            on_release: app.convert('mode')

        Button:
            text: 'Preview OBJ'
            disabled: app.busy
            size_hint_y: None
            height: dp(48)
            on_release: app.preview()

        ProgressBar:
            id: progress
            size_hint_y: None
            height: dp(12)

        Label:
            id: status
            text: 'Relative paths use the app data folder.'
            size_hint_y: None
            height: self.texture_size[1]
            text_size: self.width, None
"""


class TestApp(App):
    busy = BooleanProperty(False)

    def build(self):
        return Builder.load_string(KV)

    def on_start(self):
        try:
            for name, contents in (("sample.stl", SAMPLE_STL), ("sample.obj", SAMPLE_OBJ)):
                try:
                    with (Path(self.user_data_dir) / name).open("x", encoding="ascii") as sample:
                        sample.write(contents)
                except FileExistsError:
                    pass
        except OSError as error:
            self.root.ids.status.text = f"Could not create sample files: {error}"

    def get_path(self, text, suffix):
        path = Path(text.strip())
        if path.suffix.lower() != suffix:
            raise ValueError(f"Enter a path ending in {suffix}.")
        return Path(self.user_data_dir) / path

    def convert(self, direction):
        ids = self.root.ids
        try:
            stl = self.get_path(ids.field_stl.text, ".stl")
            if direction == "mode":
                source = stl
                destination = stl.with_stem(f"{stl.stem}-converted")
            else:
                obj = self.get_path(ids.field_obj.text, ".obj")
                source, destination = (stl, obj) if direction == "stl" else (obj, stl)
        except (OSError, ValueError) as error:
            ids.status.text = str(error)
            return

        self.busy = True
        ids.progress.value = 0
        ids.status.text = f"Converting {source.name}…"
        Thread(
            target=self.run_conversion,
            args=(source, destination, direction == "mode"),
            daemon=True,
        ).start()

    def run_conversion(self, source, destination, switch_mode):
        converter = Stl2Obj()
        try:
            if switch_mode:
                converter.stl_mode_converter(source, destination, progress_callback=self.progress)
            else:
                converter.convert(source, destination, debug=False, progress_callback=self.progress)
        except Exception as error:
            Logger.exception("stl2obj: conversion failed")
            self.finish_conversion(str(error), success=False)
        else:
            self.finish_conversion(f"Saved {destination}", success=True)

    @mainthread
    def progress(self, increment):
        self.root.ids.progress.value += increment

    @mainthread
    def finish_conversion(self, status, success):
        ids = self.root.ids
        ids.progress.value = 100 if success else 0
        ids.status.text = status
        self.busy = False

    def preview(self):
        ids = self.root.ids
        try:
            obj = self.get_path(ids.field_obj.text, ".obj")
            renderer = Renderer(source=str(obj))
            view = ModalView(size_hint=(0.8, 0.8))
            view.add_widget(renderer)
            view.open()
        except Exception as error:
            Logger.exception("stl2obj: preview failed")
            ids.status.text = f"Could not preview OBJ: {error}"


if __name__ == "__main__":
    TestApp().run()
