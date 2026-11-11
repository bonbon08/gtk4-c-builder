# hello.ui wird zur Build-Zeit durch gtkbgen in hello.h / hello.c umgewandelt
hello_gen = custom_target('hello-ui',
  input : 'hello.ui',
  output : ['hello.h', 'hello.c'],
  command : [gtkbgen, '-o', '@OUTDIR@', '-p', 'hello', '-t', 'Hello', '@INPUT@'])

executable('hello', ['main.c', hello_gen],
  dependencies : [gtk4_dep])
