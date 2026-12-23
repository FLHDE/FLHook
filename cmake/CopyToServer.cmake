# Runs after each build, for each DLL. FOLDER is the place of the DLL inside the EXE folder of a server.

function(copy exe_folder)
	file(TO_CMAKE_PATH "${exe_folder}/${FOLDER}" destination)
	# This skips files that have not changed.
	file(INSTALL ${ARGN} DESTINATION "${destination}" MESSAGE_LAZY)
endfunction()

if(NOT "$ENV{FLHOOK_COPY_PATH}" STREQUAL "")
	copy("$ENV{FLHOOK_COPY_PATH}" "${DLL}" "${PDB}")
endif()

if(CONFIG STREQUAL "Release" AND NOT "$ENV{FL_PATH}" STREQUAL "")
	copy("$ENV{FL_PATH}/EXE" "${DLL}")
endif()
