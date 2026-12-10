# Build alternativo da Parte A (plugin libgimp) com Meson.
# Uso:
#   meson setup build
#   ninja -C build
#   ninja -C build install   # instala no diretorio de plug-ins do usuario
#
# O caminho recomendado continua sendo:
#   gimptool-3.2 --install selecao-avancada.c

project('selecao-avancada', 'c', version : '0.1')

gimp = dependency('gimp-3.0', required : true)
gimpui = dependency('gimp-ui-3.0', required : true)
gegl = dependency('gegl-0.4', required : true)
gtk = dependency('gtk+-3.0', required : true)
math = meson.get_compiler('c').find_library('m', required : false)

executable('selecao-avancada',
           'selecao-avancada.c',
           dependencies : [gimp, gimpui, gegl, gtk, math],
           install : true,
           install_dir : get_option('libdir') / 'gimp' / '3.0' / 'plug-ins' / 'selecao-avancada')
