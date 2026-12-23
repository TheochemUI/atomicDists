# --------------------- Headers

install_headers('include/Distance.hpp',
                'include/DistOps.hpp',
                'include/EuclideanDistance.hpp',
                'include/LpDistance.hpp',
                'include/ManhattanDistance.hpp',
                'include/PeriodicDistance.hpp',
                'include/SimpleMatrix.hpp',
                subdir : 'atmdist')
atmdist_dep = declare_dependency(include_directories : 'include',
                                 dependencies : ranges_dep,
                                 version : meson.project_version())
meson.override_dependency('atmdist', atmdist_dep)
import('pkgconfig').generate(name : 'atmdist',
                             description : 'Distances between atomic configurations',
                             subdirs : 'atmdist')

# --------------------- Program

_with_program = minimage_dep.found() and readcon_dep.found() and json_dep.found()
if _with_program
  _args = []
  _formats = []
  if get_option('with_apache_arrow')
    _args += '-DWITH_APACHE_ARROW'
    # Arrow needs C++20 from version 23 on
    _formats += static_library('arrow_file', 'arrow_file.cpp',
                               dependencies : [atmdist_dep,
                                               dependency('arrow')],
                               override_options : ['cpp_std=c++20'])
  endif
  # A readcon-core that is built here is installed as a shared library
  _rpath = ''
  if readcon_dep.type_name() == 'internal'
    _rpath = get_option('prefix') / get_option('libdir')
  endif
  atmdist = executable('atmdist', 'atmdist.cpp',
                       cpp_args : _args,
                       dependencies : [atmdist_dep, minimage_dep,
                                       readcon_dep, json_dep],
                       link_with : _formats,
                       install : true,
                       install_rpath : _rpath)
endif
