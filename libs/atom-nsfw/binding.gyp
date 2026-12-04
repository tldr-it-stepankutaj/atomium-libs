{
  'targets': [
    {
      'target_name': 'nsfw',
      'sources': [
        'src/NSFW.cpp',
        'src/Queue.cpp',
        'src/NativeInterface.cpp',
        'includes/NSFW.h',
        'includes/Queue.h',
        'includes/NativeInterface.h',
      ],
      'include_dirs': [
        '<!(node -p "require(\'node-addon-api\').include_dir")',
        'includes',
      ],
      # N-API: no V8 headers, so no C++20 requirement and no per-Electron rebuilds.
      'defines': ['NAPI_VERSION=8', 'NAPI_CPP_EXCEPTIONS'],
      'cflags!': ['-fno-exceptions'],
      'cflags_cc!': ['-fno-exceptions'],
      'cflags_cc': ['-std=c++17', '-fexceptions'],
      'xcode_settings': {
        'GCC_ENABLE_CPP_EXCEPTIONS': 'YES',
        'CLANG_CXX_LANGUAGE_STANDARD': 'c++17',
        'CLANG_CXX_LIBRARY': 'libc++',
        'MACOSX_DEPLOYMENT_TARGET': '11.0',
      },
      'msvs_settings': {
        'VCCLCompilerTool': {
          'ExceptionHandling': 1,
          'AdditionalOptions': ['/std:c++17'],
          'DisableSpecificWarnings': ['4506', '4538', '4793'],
        },
        'VCLinkerTool': {
          'AdditionalOptions': ['/ignore:4248'],
        },
      },
      'conditions': [
        ['OS=="win"', {
          'sources': [
            'src/win32/Controller.cpp',
            'src/win32/Watcher.cpp',
            'includes/win32/Controller.h',
            'includes/win32/Watcher.h',
          ],
        }],
        ['OS=="mac"', {
          'sources': [
            'src/osx/RunLoop.cpp',
            'src/osx/FSEventsService.cpp',
            'includes/osx/RunLoop.h',
            'includes/osx/FSEventsService.h',
          ],
          'xcode_settings': {
            'OTHER_CFLAGS': ['-Wno-unknown-pragmas'],
          },
          'link_settings': {
            'xcode_settings': {
              'OTHER_LDFLAGS': ['-framework CoreServices'],
            },
          },
        }],
        ['OS=="linux" or OS=="freebsd"', {
          'sources': [
            'src/linux/InotifyEventLoop.cpp',
            'src/linux/InotifyTree.cpp',
            'src/linux/InotifyService.cpp',
            'includes/linux/InotifyEventLoop.h',
            'includes/linux/InotifyTree.h',
            'includes/linux/InotifyService.h',
          ],
          'cflags': ['-Wno-unknown-pragmas'],
          'ldflags': ['-s'],
        }],
        ['OS=="mac" or OS=="linux" or OS=="freebsd"', {
          'defines': [
            'HAVE_STDDEF_H=1',
            'HAVE_STDLIB_H=1',
            'HAVE_UNISTD_H=1',
          ],
        }],
        ['OS=="freebsd"', {
          'include_dirs': ['/usr/local/include'],
        }],
      ],
    }
  ]
}
