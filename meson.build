project('gtk4-c-builder', 'c',
  version : '0.2.0',
  license : 'MIT',
  meson_version : '>= 0.60',
  default_options : ['c_std=gnu11', 'warning_level=1'])

glib_dep = dependency('glib-2.0', version : '>= 2.74')
xml_dep = dependency('libxml-2.0')
gtk4_dep = dependency('gtk4', version : '>= 4.12')
json_dep = dependency('json-glib-1.0', required : get_option('mcp'))

# Gemeinsamer Kern: Modell, Katalog, Bearbeitungsregeln, GTK-Introspektion, Codegen
common_lib = static_library('gtkbcommon',
  ['common/uitree.c', 'common/catalog.c', 'common/edit.c',
   'common/gtkintro.c', 'common/codegen.c'],
  dependencies : [glib_dep, xml_dep, gtk4_dep])

common_dep = declare_dependency(
  link_with : common_lib,
  include_directories : include_directories('common'),
  dependencies : [glib_dep, xml_dep, gtk4_dep])

# Generator: .ui -> .h/.c
gtkbgen = executable('gtkbgen', 'tools/gtkbgen.c',
  dependencies : [common_dep],
  install : true)

# Designer: visueller Builder (als Bibliothek, damit Tests ihn einbinden können)
designer_lib = static_library('gtkbdesigner',
  ['designer/app.c', 'designer/actions.c', 'designer/canvas.c', 'designer/props.c'],
  dependencies : [common_dep])

designer_dep = declare_dependency(
  link_with : designer_lib,
  include_directories : include_directories('designer'),
  dependencies : [common_dep])

designer = executable('gtkb-designer', 'designer/main.c',
  dependencies : [designer_dep],
  install : true)

# MCP-Server: lässt KI-Assistenten Oberflächen bauen
if json_dep.found()
  gtkb_mcp = executable('gtkb-mcp', 'mcp/gtkb-mcp.c',
    dependencies : [common_dep, json_dep],
    install : true)
endif

subdir('examples/hello')
subdir('examples/notes')
subdir('tests')
