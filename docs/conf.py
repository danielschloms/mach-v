"""Sphinx configuration of the Mach-V documentation.

Build: sphinx-build -b html docs docs/_build/html (needs doxygen, graphviz
and docs/requirements.txt). Exhale runs Doxygen (docs/Doxyfile) and generates the
API pages into docs/api/.
"""

project = "Mach-V"
author = "Daniel Schloms"
copyright = "Daniel Schloms"

extensions = [
    "breathe",
    "exhale",
    "myst_parser",
    "sphinx.ext.graphviz",
]

# Diagrams ({graphviz} blocks) as SVG, which scales and keeps text selectable
graphviz_output_format = "svg"

# Markdown pages, and Markdown documents included from the repository
source_suffix = {".rst": "restructuredtext", ".md": "markdown"}
myst_heading_anchors = 3
exclude_patterns = ["_build", "_doxygen"]

# C++ API from Doxygen's XML
breathe_projects = {"Mach-V": "_doxygen/xml"}
breathe_default_project = "Mach-V"
primary_domain = "cpp"
highlight_language = "cpp"

exhale_args = {
    "containmentFolder": "./api",
    "rootFileName": "library_root.rst",
    "rootFileTitle": "API",
    "doxygenStripFromPath": "..",
    "createTreeView": True,
    # All generated pages are orphans: the sidebar shows the hand-written
    # module pages (reference/), library_root only the class and file trees
    "unabridgedOrphanKinds": [
        "class", "define", "dir", "enum", "enumvalue", "file",
        "function", "group", "namespace", "page", "struct", "typedef", "union",
        "variable",
    ],
    # Furo shows the contents of a page in its sidebar, and marks a contents
    # directive in the page as an error
    "contentsDirectives": False,
    "exhaleExecutesDoxygen": True,
    "exhaleUseDoxyfile": True,
}

# Breathe declares nested classes on their own and on their parent's page,
# and confuses members with namespace scope names of the same name (e.g.
# vext::State::vl and the CSR number vl)
suppress_warnings = ["duplicate_declaration.cpp"]

html_theme = "furo"
html_title = "Mach-V"
