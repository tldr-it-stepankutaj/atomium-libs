{
  # Test fixtures only: the tree-sitter-json grammar (ABI 10) wrapped once the
  # modern way (node-addon-api, type-tagged external) and once the legacy way
  # (nan, V8 internal field) that the grammars bundled with Atomium use.
  'targets': [
    {
      'target_name': 'json_napi',
      'sources': ['parser.c', 'binding-napi.cc'],
      'include_dirs': ['.', '<!(node -p "require(\'node-addon-api\').include_dir")'],
      'defines': ['NAPI_VERSION=8', 'NAPI_CPP_EXCEPTIONS'],
      'cflags!': ['-fno-exceptions'],
      'cflags_cc!': ['-fno-exceptions'],
      'cflags_c': ['-std=c99'],
      'conditions': [
        ['OS=="mac"', {'xcode_settings': {'GCC_ENABLE_CPP_EXCEPTIONS': 'YES', 'MACOSX_DEPLOYMENT_TARGET': '11.0'}}],
        ['OS=="win"', {'msvs_settings': {'VCCLCompilerTool': {'ExceptionHandling': 1}}}],
      ],
    },
    {
      'target_name': 'json_nan',
      'sources': ['parser.c', 'binding-nan.cc'],
      'include_dirs': ['.', '<!(node -e "require(\'nan\')")'],
      'cflags_c': ['-std=c99'],
      'conditions': [
        ['OS=="mac"', {'xcode_settings': {'MACOSX_DEPLOYMENT_TARGET': '11.0'}}],
      ],
    },
  ],
}
