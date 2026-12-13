# SPDX-License-Identifier: AGPL-3.0-only
ayaori_add_plugin(NoRef ID org.ayaori.noref VENDOR Ayaori VERSION ${PROJECT_VERSION} ROLE instrument MIDI
    SOURCES player.cpp)
if(BUILD_TESTING)
    add_executable(test_player ../tests/player.cpp player.cpp)
    target_link_libraries(test_player PRIVATE Ayaori::SDK)
    if(CMAKE_CXX_FLAGS MATCHES "sanitize")
        target_compile_definitions(test_player PRIVATE NR_SAN=1)
    endif()
    add_test(NAME player COMMAND test_player)
endif()
