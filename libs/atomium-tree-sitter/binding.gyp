{
  'targets': [
    {
      'target_name': 'tree_sitter_runtime_binding',
      'dependencies': ['tree_sitter'],
      'sources': [
        'src/binding.cc',
        'src/conversions.cc',
        'src/language.cc',
        'src/logger.cc',
        'src/node.cc',
        'src/parser.cc',
        'src/query.cc',
        'src/tree.cc',
        'src/tree_cursor.cc',
      ],
      'include_dirs': [
        'vendor/tree-sitter/lib/include',
        '<!(node -p "require(\'node-addon-api\').include_dir")',
      ],
      # N-API: ABI-stable, no V8 headers (no C++20 requirement, no per-Electron rebuild)
      'defines': ['NAPI_VERSION=8', 'NAPI_CPP_EXCEPTIONS'],
      'cflags!': ['-fno-exceptions'],
      'cflags_cc!': ['-fno-exceptions'],
      'conditions': [
        ['OS=="mac"', {
          'xcode_settings': {
            'CLANG_CXX_LANGUAGE_STANDARD': 'c++17',
            'CLANG_CXX_LIBRARY': 'libc++',
            'GCC_ENABLE_CPP_EXCEPTIONS': 'YES',
            'MACOSX_DEPLOYMENT_TARGET': '11.0',
          },
        }],
        ['OS in "linux solaris freebsd"', {
          'cflags_cc': [
            '-std=c++17',
            '-fexceptions',
          ],
          'libraries': ['-ldl'],
        }],
        ['OS=="win"', {
          'msvs_settings': {
            'VCCLCompilerTool': {
              'ExceptionHandling': 1,
              'AdditionalOptions': ['/EHsc', '/std:c++17'],
            },
          },
          'msvs_disabled_warnings': [
            4244,  # conversion from 'double' to 'int', possible loss of data
            4267,  # conversion from 'size_t' to 'int', possible loss of data
            4530,  # C++ exception handler used, but unwind semantics are not enabled
          ],
        }],
      ],
    },
    {
      'target_name': 'tree_sitter',
      'type': 'static_library',
      'sources': [
        'vendor/tree-sitter/lib/src/lib.c',
      ],
      'include_dirs': [
        'vendor/tree-sitter/lib/src',
        'vendor/tree-sitter/lib/include',
      ],
      'cflags': [
        '-std=c99',
      ],
      'conditions': [
        ['OS=="mac"', {
          'xcode_settings': {
            'MACOSX_DEPLOYMENT_TARGET': '11.0',
          },
        }],
      ],
    },
  ],
}
