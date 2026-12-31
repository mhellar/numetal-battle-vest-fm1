# SPDX-License-Identifier: GPL-3.0-only
# NU//METAL SKRATCHMASTER: BATTLE VEST EDITION by Mark Hellar (github.com/mhellar/numetal-battle-vest-fm1): the Dinghy
# family glue (core-glue/dinghy/) over the unmodified firmware in cores/BattleVest, in its host mode (DINGHY_HOST).
# platform.c includes "../../tests/host.c" (a program: script, WAV, main), so clang's -ivfsoverlay maps that path to
# battlevest_host.c, as core_cultbox.cmake does. The headers are committed (NO_GEN).
include(${CMAKE_CURRENT_LIST_DIR}/dinghy.cmake)
set(_bv ${CMAKE_SOURCE_DIR}/cores/BattleVest)
set(_bv_ver 1.0.1)
set(_bv_vfs ${CMAKE_BINARY_DIR}/dinghy/battlevest_vfs.yaml)
file(WRITE ${_bv_vfs} "{ \"version\": 0, \"case-sensitive\": \"false\", \"roots\": [ { \"type\": \"file\", \"name\": \"${_bv}/tests/host.c\", \"external-contents\": \"${CMAKE_CURRENT_LIST_DIR}/battlevest_host.c\" } ] }\n")
fm1_add_core(battlevest ${CMAKE_CURRENT_LIST_DIR} SOURCE ${_bv}
             UNIT core_battlevest.c DESC core_battlevest_desc.c FAMILY dinghy LICENSE GPL-3.0-only
             EXTRA_SOURCES battlevest_pd_core.c battlevest_pd_looper.c battlevest_pd_deck.c
             CREDITS "NU//METAL SKRATCHMASTER: BATTLE VEST EDITION by Mark Hellar (Hellar Studios). Built on Dinghy by zvenson, over Felucca's platform and Pendel's tape and DSP by Leo Kuroshita (Hügelton Instruments), with SLOOP's changes by isod89. GPL-3.0-only. The screen's font: Terminus (Dimitar Toshkov Zhekov), SIL Open Font License 1.1."
             CREDITS_FILES ${_bv}/assets/fonts/Terminus-LICENSE.txt
             NO_GEN VERSION ${_bv_ver} DEFINES APP_VER="${_bv_ver}"
             INCLUDES ${_bv}/firmware/src ${_bv}/firmware/gen ${CMAKE_CURRENT_LIST_DIR}
             FLAGS "-Dsection(x)=aligned(8)" "-ivfsoverlay" "${_bv_vfs}")
if(TARGET core_battlevest_obj)
    set_property(SOURCE ${CMAKE_CURRENT_LIST_DIR}/core_battlevest.c APPEND PROPERTY OBJECT_DEPENDS
                 ${CMAKE_CURRENT_LIST_DIR}/battlevest_host.c ${_bv_vfs})
endif()
dinghy_core(battlevest core_battlevest.c)
# WANTS ain1: the host's audio input is what GRAB and REC take (the FM-1's USB audio in). Without one the demo beat
# (EDIT + REC) is there to grab. The run turns the demo beat on: no key makes a sound before there is a loop.
fm1_add_rfm1(battlevest WANTS ain1 AUTHORS "Mark Hellar"
             LICENSE_FILES "GPL-3.0-only ({name})=LICENSE" "LICENSING.md ({name})=LICENSING.md"
                           "OFL-1.1 (the Terminus font in {name})=assets/fonts/Terminus-LICENSE.txt"
             RUN_ARGS --audio-in ${CMAKE_SOURCE_DIR}/core-glue/elasticat/test_folder/audio/testloop_bpm120.wav)
