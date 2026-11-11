test('model',
  executable('test-model', 'test_model.c', dependencies : [common_dep]))

test('codegen',
  executable('test-codegen', 'test_codegen.c', dependencies : [common_dep]))

test('notes-store',
  executable('test-notes-store', 'test_notes_store.c', dependencies : [notes_dep]))

# Fehlerhafte .ui-Datei: gtkbgen muss mit Fehler enden
test('gtkbgen-rejects-errors', gtkbgen,
  args : ['-o', meson.current_build_dir(), files('data/broken.ui')],
  should_fail : true)

if json_dep.found()
  python = find_program('python3')
  test('mcp', python, args : [files('test_mcp.py'), gtkb_mcp])
endif

# GUI-Tests laufen in einem unsichtbaren Broadway-Display (sonst übersprungen)
run_gui = find_program('run-gui.sh')

test('designer-gui', run_gui,
  args : [executable('test-designer-gui', 'test_designer_gui.c', dependencies : [designer_dep])],
  is_parallel : false, timeout : 60)

test('notes-gui', run_gui,
  args : [executable('test-notes-gui', 'test_notes_gui.c', dependencies : [notes_dep])],
  is_parallel : false, timeout : 60)
