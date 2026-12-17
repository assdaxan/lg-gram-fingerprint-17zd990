# Modified 2026-12-18 for the 17ZD990 port. See NOTICE.
foreach t : ['proto', 'tls']
  test(t, executable('test-' + t, 'test-' + t + '.c', dependencies: [core_dep, ssl]))
endforeach
test('match', executable('test-match', 'test-match.c', dependencies: [core_dep, match_dep]))
test('tpm-policy', find_program('test-tpm-policy.sh'))
test('tpm', executable('test-tpm', 'test-tpm.c', '../src/error.c',
    include_directories: core_inc, dependencies: [glib, crypto]))
test('compat', executable('test-compat', 'test-compat.c', dependencies: core_dep))
if get_option('driver')
  test('session', executable('test-session', 'test-session.c', '../src/tod-geneva.c',
    dependencies: [core_dep,match_dep,ssl,tod,dependency('libfprint-2')],
    link_args: ['-Wl,--wrap=gv_key_read', '-Wl,--wrap=gv_config_load',
                '-Wl,--wrap=gv_board_valid', '-Wl,--wrap=fpi_device_get_udev_data']),timeout: 45)
endif
mbed = dependency('mbedtls', version: '>= 3.6', required: false)
if mbed.found()
  test('mbedtls', executable('test-mbedtls', 'test-mbedtls.c', dependencies: [core_dep,mbed]))
endif
if get_option('driver')
  executable('load-tod', 'load-tod.c', dependencies: dependency('libfprint-2'))
endif
