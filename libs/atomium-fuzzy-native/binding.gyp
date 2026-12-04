{
  'targets': [
    {
      'target_name': 'fuzzy-native',
      'sources': [
        'src/binding.cpp',
        'src/score_match.cpp',
        'src/MatcherBase.cpp',
      ],
      'include_dirs': ['<!(node -p "require(\'node-addon-api\').include_dir")'],
      # N-API: no V8 headers, so no C++20 requirement and no per-Electron rebuilds.
      'defines': ['NAPI_VERSION=8', 'NAPI_CPP_EXCEPTIONS'],
      'cflags!': ['-fno-exceptions'],
      'cflags_cc!': ['-fno-exceptions'],
      'cflags': ['-O3'],
      'cflags_cc': ['-std=c++17', '-fexceptions'],
      'xcode_settings': {
        'GCC_ENABLE_CPP_EXCEPTIONS': 'YES',
        'CLANG_CXX_LANGUAGE_STANDARD': 'c++17',
        'CLANG_CXX_LIBRARY': 'libc++',
        'MACOSX_DEPLOYMENT_TARGET': '11.0',
        'OTHER_CFLAGS': ['-O3'],
      },
      'msvs_settings': {
        'VCCLCompilerTool': {
          'ExceptionHandling': 1,
          'AdditionalOptions': ['/std:c++17'],
        },
      },
      'conditions': [
        ['OS == "win"', {
          'msvs_disabled_warnings': [4267],  # size_t -> int
        }],
        ['OS == "linux"', {
          'ldflags': ['-s'],
        }],
      ],
    }
  ]
}
