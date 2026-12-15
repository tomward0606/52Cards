# Runs one of the game's test scripts in a fresh data folder
# (ctest -R game_smoke, game_endgame, game_soak).
#   cmake -DEXE=<game> -DSCRIPT=<script> -DDATA=<folder> [-DSEED=<n>]
#         [-DXVFB=<xvfb-run>] [-DSCREEN=<WxH>] -P run_smoke.cmake
if(NOT SEED)
  set(SEED 1)
endif()
if(NOT SCREEN)
  set(SCREEN 1280x720)
endif()
file(REMOVE_RECURSE "${DATA}")
file(MAKE_DIRECTORY "${DATA}")
set(cmd "${EXE}" --script "${SCRIPT}" --data "${DATA}" --seed ${SEED} --no-audio)
if(XVFB)
  set(cmd "${XVFB}" -a -s "-screen 0 ${SCREEN}x24" ${cmd})
endif()
# Sanitizer builds: ignore known leaks inside the GL driver (see lsan.supp).
set(ENV{LSAN_OPTIONS} "suppressions=${CMAKE_CURRENT_LIST_DIR}/lsan.supp:print_suppressions=0")
execute_process(COMMAND ${cmd} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
message("${out}")
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "${SCRIPT} failed (exit ${rc})\n${err}")
endif()
