{
  'targets': [
    {
      'target_name': 'fuzzy-native',
      'include_dirs': [ '<!(node -e "require(\'nan\')")' ],
      # Electron 45 / current V8 headers require C++20 (v8-internal.h uses `requires`).
      'cflags_cc': [
        '-std=c++20',
      ],
      'cflags': [
        '-O3',
      ],
      'xcode_settings': {
        'OTHER_CPLUSPLUSFLAGS': [
          '-std=c++20',
          '-O3',
          '-stdlib=libc++',
        ],
        'CLANG_CXX_LANGUAGE_STANDARD': 'c++20',
        # libc++ with C++20 needs a modern deployment target (Electron 45 requires macOS 12+).
        'MACOSX_DEPLOYMENT_TARGET': '12.0',
      },
      'sources': [
        'src/binding.cpp',
        'src/score_match.cpp',
        'src/MatcherBase.cpp',
      ],
      'conditions': [
        ['OS == "win"', {
          'defines': ['_HAS_EXCEPTIONS'],
          'msvs_settings': {
            'VCCLCompilerTool': {
              'AdditionalOptions': ['/std:c++20'],
            },
          },
          'msvs_disabled_warnings': [
            4267,  # conversion from 'size_t' to 'int', possible loss of data
            4530,  # exception unwinding
          ],
        }],
        ['OS == "linux"', {
          'ldflags': [
            '-s',
          ],
        }],
      ],
    }
  ]
}
