project('atomicDists', 'cpp',
  version : '0.0.1',
  license : 'MIT',
  meson_version : '>=1.1.0',
  default_options : ['warning_level=3',
                     'cpp_std=c++17'])

# --------------------- Dependencies

# Needed by the headers
ranges_dep = dependency('range-v3', version : '>=0.11.0')

# Needed by the program and, for minimage, by PeriodicDistance.hpp
_cli = get_option('with_cli')
_cli = _cli.enable_if(get_option('with_apache_arrow'),
                      error_message : 'with_apache_arrow is a format of the program')
_cli = _cli.disable_auto_if(meson.is_subproject())
minimage_dep = dependency('minimage', version : '>=0.3.5',
                          required : _cli,
                          allow_fallback : true,
                          default_options : ['with_tests=false',
                                             'with_examples=false'])
readcon_dep = dependency('readcon-core', version : '>=0.27',
                         required : _cli,
                         allow_fallback : true)
json_dep = dependency('nlohmann_json', required : _cli)

# --------------------- Library and program

subdir('CppCore') # defines atmdist_dep and, when it is built, atmdist

if get_option('with_examples')
  subdir('examples')
endif

# ------------------------ Tests

if get_option('with_tests')
  gtest_dep = dependency('gtest', main : true)
  test_array = [#
    ['SimpleMatrix', 'testSimpleMatrix', 'TestSimpleMatrix.cc'],
    ['EuclideanDistance', 'testEuclideanDistance', 'TestEuclideanDistance.cc'],
    ['ManhattanDistance', 'testManhattanDistance', 'TestManhattanDistance.cc'],
    ['LpDistance', 'testLpDistance', 'TestLpDistance.cc'],
    ['DistOps', 'testDistOps', 'TestDistOps.cc'],
  ]
  if minimage_dep.found()
    test_array += [#
      ['PeriodicDistance', 'testPeriodicDistance', 'TestPeriodicDistance.cc'],
    ]
  endif
  foreach test : test_array
    test(test.get(0),
         executable(test.get(1),
                    'CppCore/gtests' / test.get(2),
                    dependencies : [atmdist_dep, minimage_dep, gtest_dep]))
  endforeach

  if _with_program
    _modules = ['numpy', 'scipy']
    _formats = []
    if get_option('with_apache_arrow')
      _modules += 'pyarrow'
      _formats += '--arrow'
    endif
    python = import('python').find_installation('python3', modules : _modules)
    test('atmdist', python,
         args : [files('scripts/scipy_tester.py'), atmdist, _formats])
  endif
endif

summary({'Program atmdist' : _with_program,
         'Arrow files' : get_option('with_apache_arrow'),
         'Examples' : get_option('with_examples'),
         'Tests' : get_option('with_tests')},
        bool_yn : true)
