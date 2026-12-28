# Makes the files of a release in OUT: the plugin for ARCH with its license notices, and the source code it was built from.
# Run by the target "release" with DLL, ARCH, VERSION, OUT and WORK.
function(run)
  execute_process(COMMAND ${ARGN} RESULT_VARIABLE failed)
  if(failed)
    message(FATAL_ERROR "Failed: ${ARGN}")
  endif()
endfunction()

find_package(Git REQUIRED)
execute_process(COMMAND ${GIT_EXECUTABLE} status --porcelain OUTPUT_VARIABLE changes RESULT_VARIABLE failed)
if(failed OR changes)
  message(FATAL_ERROR "Commit all changes first, so that the source code matches the DLL.\n${changes}")
endif()

set(name NppInlineMarkdown-${VERSION})
file(REMOVE_RECURSE ${WORK})
# Plugins Admin needs the DLL at the top of the zip. The notices refer to the license of MathJax by this path.
file(COPY ${DLL} LICENSE THIRD_PARTY_NOTICES.md DESTINATION ${WORK})
file(COPY third_party/mathjax/LICENSE DESTINATION ${WORK}/third_party/mathjax)
file(REMOVE ${OUT}/${name}-${ARCH}.zip ${OUT}/${name}-source.zip)
execute_process(COMMAND ${CMAKE_COMMAND} -E tar cf ${OUT}/${name}-${ARCH}.zip --format=zip NppInlineMarkdown.dll LICENSE THIRD_PARTY_NOTICES.md third_party/mathjax/LICENSE
  WORKING_DIRECTORY ${WORK} RESULT_VARIABLE failed)
if(failed)
  message(FATAL_ERROR "The zip was not made.")
endif()
run(${GIT_EXECUTABLE} archive --format=zip --prefix=${name}/ -o ${OUT}/${name}-source.zip HEAD)

foreach(file ${name}-${ARCH}.zip ${name}-source.zip)
  file(SHA256 ${OUT}/${file} hash)
  message(STATUS "${file} SHA-256 ${hash}")
endforeach()
