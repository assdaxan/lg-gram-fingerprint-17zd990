# The runtime package never installs these. Keep device I/O out of both test binaries.
maintenance = files('create-key.c', 'key-wrap.c', 'provision.c')
maintenance_inc = include_directories('.')
executable('lg-gram-fp-setup', 'main.c', 'transport.c', maintenance,
           dependencies: core_dep, install: false)
if get_option('tests')
  test('key', executable('test-key', '../tests/test-key.c', 'create-key.c', 'key-wrap.c',
      include_directories: maintenance_inc, dependencies: core_dep), suite: 'setup')
  executable('mock-pair', '../tests/mock-pair.c', 'provision.c', 'key-wrap.c',
      include_directories: maintenance_inc, dependencies: core_dep,
      link_args: ['-Wl,--wrap=gv_key_read', '-Wl,--wrap=g_usleep'])
endif
