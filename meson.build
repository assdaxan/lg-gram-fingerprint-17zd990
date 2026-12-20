# Modified 2026-12-18 for the 17ZD990 port. See NOTICE.
project('lg-gram-fingerprint', 'c', 'cpp',
  version: '0.5.2',
  license: 'LGPL-2.1-or-later',
  meson_version: '>= 0.62',
  default_options: ['c_std=gnu11', 'cpp_std=c++17', 'warning_level=2', 'werror=true',
                    'buildtype=debugoptimized'])

add_project_arguments('-Wno-unused-parameter', '-Wno-missing-field-initializers',
                      language: ['c', 'cpp'])

add_project_arguments('-fstack-protector-strong', language: ['c', 'cpp'])
add_project_link_arguments('-Wl,-z,relro,-z,now', language: ['c', 'cpp'])

glib = dependency('glib-2.0', version: '>= 2.68')
gio = dependency('gio-2.0')
ssl = dependency('libssl', version: '>= 3.0')
crypto = dependency('libcrypto', version: '>= 3.0')

core_inc = include_directories('src')
core = static_library('geneva-core',
  'src/compat.c', 'src/tpm-credential.c', 'src/error.c', 'src/proto.c', 'src/tls.c', 'src/device.c', 'src/sensor.c', 'src/hw.c',
  include_directories: core_inc,
  dependencies: [glib, gio, crypto, ssl],
  pic: true)
core_dep = declare_dependency(link_with: core, include_directories: core_inc,
                              dependencies: [glib, gio, crypto, ssl])

opencv = dependency('opencv4', version: '>= 4.5')
# SIGFM (LGPL-2.1+), with unused serialization code removed.
sigfm = static_library('sigfm', 'src/sigfm/sigfm.cpp',
  dependencies: opencv,
  override_options: ['warning_level=0', 'werror=false'],
  pic: true)
match = static_library('geneva-match', 'src/match.cpp',
  include_directories: core_inc,
  dependencies: [glib, opencv],
  link_with: sigfm,
  pic: true)
match_dep = declare_dependency(link_with: [match, sigfm], include_directories: core_inc,
                               dependencies: [glib, opencv])

executable('lg-gram-fp-compat', 'tools/lg-gram-fp-compat.c',
  dependencies: core_dep,
  install: true)

if get_option('driver')
  tod = dependency('libfprint-2-tod-1')
  tod_dir = get_option('prefix') / get_option('libdir') / 'libfprint-2/tod-1'
  shared_module('lg-gram-fingerprint', 'src/tod-geneva.c',
    name_prefix: 'libfprint-2-tod-',
    dependencies: [core_dep, match_dep, tod, dependency('libfprint-2')],
    gnu_symbol_visibility: 'hidden',
    link_args: ['-Wl,--exclude-libs,ALL'],
    install: true,
    install_dir: tod_dir)
endif

install_data('data/60-lg-gram-fingerprint.rules', install_dir: get_option('udevrulesdir'))
install_data('data/fprintd.conf', rename: 'lg-gram-fingerprint.conf',
             install_dir: get_option('systemdunitdir') / 'fprintd.service.d')

if get_option('tests')
  subdir('tests')
endif
install_data('data/bind', install_dir: get_option('prefix') / 'lib/lg-gram-fp-17zd990-compat', install_mode: 'rwxr-xr-x')

if get_option('setup')
  subdir('setup')
endif
