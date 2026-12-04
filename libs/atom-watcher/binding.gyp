{
    "targets": [{
        "target_name": "watcher",
        "sources": [
            "src/binding.cpp",
            "src/hub.cpp",
            "src/log.cpp",
            "src/errable.cpp",
            "src/queue.cpp",
            "src/lock.cpp",
            "src/message.cpp",
            "src/message_buffer.cpp",
            "src/thread_starter.cpp",
            "src/main_notifier.cpp",
            "src/thread.cpp",
            "src/status.cpp",
            "src/worker/worker_thread.cpp",
            "src/worker/recent_file_cache.cpp",
            "src/polling/directory_record.cpp",
            "src/polling/polled_root.cpp",
            "src/polling/polling_iterator.cpp",
            "src/polling/polling_thread.cpp",
            "src/helper/libuv.cpp",
            "src/napi/async_callback.cpp",
            "src/napi/all_callback.cpp",
            "src/napi/functional_callback.cpp",
            "src/napi/options.cpp"
        ],
        "include_dirs": [
            "<!(node -p \"require('node-addon-api').include_dir\")"
        ],
        # N-API: no V8 headers, so no C++20 requirement and no per-Electron rebuilds.
        "defines": ["NAPI_VERSION=8", "NAPI_CPP_EXCEPTIONS"],
        "cflags!": ["-fno-exceptions"],
        "cflags_cc!": ["-fno-exceptions"],
        "cflags_cc": ["-std=c++17", "-fexceptions", "-Wall"],
        "xcode_settings": {
            "GCC_ENABLE_CPP_EXCEPTIONS": "YES",
            "CLANG_CXX_LANGUAGE_STANDARD": "c++17",
            "CLANG_CXX_LIBRARY": "libc++",
            "MACOSX_DEPLOYMENT_TARGET": "11.0"
        },
        "msvs_settings": {
            "VCCLCompilerTool": {
                "AdditionalOptions": ["/std:c++17"],
                "ExceptionHandling": 1,
                "WarningLevel": 3
            }
        },
        "conditions": [
            ["OS=='mac'", {
                "defines": [
                    'PLATFORM_MACOS'
                ],
                "sources": [
                    "src/helper/common_posix.cpp",
                    "src/helper/macos/helper.cpp",
                    "src/worker/macos/macos_worker_platform.cpp",
                    "src/worker/macos/batch_handler.cpp",
                    "src/worker/macos/rename_buffer.cpp",
                    "src/worker/macos/subscription.cpp"
                ],
                "link_settings": {
                    "xcode_settings": {
                        "OTHER_LDFLAGS": [
                            "-framework CoreServices"
                        ],
                        "OTHER_CFLAGS": [
                            "-Wno-unknown-pragmas"
                        ]
                    }
                },
                "xcode_settings": {
                    "GCC_ENABLE_CPP_EXCEPTIONS": "YES",
                    "CLANG_CXX_LANGUAGE_STANDARD": "c++17",
                    "CLANG_CXX_LIBRARY": "libc++",
                    "MACOSX_DEPLOYMENT_TARGET": "11.0"
                }
            }],
            ["OS=='win'", {
                "defines": [
                    'PLATFORM_WINDOWS'
                ],
                "sources": [
                    "src/helper/common_win.cpp",
                    "src/helper/windows/helper.cpp",
                    "src/worker/windows/subscription.cpp",
                    "src/worker/windows/windows_worker_platform.cpp"
                ]
            }],
            ["OS=='linux'", {
                "defines": [
                    'PLATFORM_LINUX'
                ],
                "sources": [
                    "src/helper/common_posix.cpp",
                    "src/worker/linux/pipe.cpp",
                    "src/worker/linux/side_effect.cpp",
                    "src/worker/linux/cookie_jar.cpp",
                    "src/worker/linux/watched_directory.cpp",
                    "src/worker/linux/watch_registry.cpp",
                    "src/worker/linux/linux_worker_platform.cpp"
                ]
            }]
        ]
    }]
}
