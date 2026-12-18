# The runtime package never installs these. Keep device I/O out of the tests.
maintenance = files('key-wrap.c', 'provision.c', 'policy.c')
maintenance_inc = include_directories('.')
executable('lg-gram-fp-setup', 'main.c', 'transport.c', maintenance,
           dependencies: core_dep, install: false)
executable('lg-gram-fp-autopair', 'boot.c', 'autopair.c', 'transport.c', maintenance,
           dependencies: core_dep, install: get_option('autopair'),
           install_dir: 'lib/lg-gram-fp-17zd990-autopair', install_tag: 'autopair')
if get_option('tests')
  test('boot-policy', find_program('python3'), args: [files('../tests/test-autopair.py')], suite: 'setup')
  test('key', executable('test-key', '../tests/test-key.c', 'key-wrap.c',
      include_directories: maintenance_inc, dependencies: core_dep), suite: 'setup')
  test('power', executable('test-power', '../tests/test-power.c', 'policy.c',
      include_directories: maintenance_inc, dependencies: core_dep), suite: 'setup')
  executable('mock-pair', '../tests/mock-pair.c', 'autopair.c', 'provision.c', 'key-wrap.c',
      include_directories: maintenance_inc, dependencies: core_dep,
      link_args: ['-Wl,--wrap=gv_key_read', '-Wl,--wrap=g_usleep'])
endif
