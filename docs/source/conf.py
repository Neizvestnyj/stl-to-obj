from importlib.metadata import version as distribution_version

project = "stl2obj"
author = "Neizvestnyj"
copyright = "2022–2026, Neizvestnyj"
release = distribution_version(project)
version = ".".join(release.split(".")[:2])

html_theme = "sphinx_rtd_theme"
html_baseurl = "https://stl-to-obj.readthedocs.io/en/latest/"
html_static_path = ["_static"]
html_logo = "_static/logo.png"
