# notes.ui -> notes.h / notes.c (beim Bauen mit gtkbgen)
notes_gen = custom_target('notes-ui',
  input : 'notes.ui',
  output : ['notes.h', 'notes.c'],
  command : [gtkbgen, '--quiet', '-o', '@OUTDIR@', '-p', 'notes', '-t', 'Notes', '@INPUT@'])

# Logik als Bibliothek, damit die Tests sie ohne main() benutzen können
notes_lib = static_library('notesapp',
  ['notes-app.c', 'notes-store.c', notes_gen],
  dependencies : [gtk4_dep])

notes_dep = declare_dependency(
  link_with : notes_lib,
  sources : [notes_gen[0]],
  include_directories : include_directories('.'),
  dependencies : [gtk4_dep])

executable('gtkb-notes', 'main.c',
  dependencies : [notes_dep],
  install : true)
