# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs check_carbon_names.py on a copy of cfm_toolbox.c without "_HIWindowPaintOne": the check must fail and name it.
file(READ ${TOOLBOX} text)
string(REPLACE "\"_HIWindowPaintOne\"," "" text "${text}")
file(MAKE_DIRECTORY ${WORK})
file(WRITE ${WORK}/cfm_toolbox.c "${text}")
get_filename_component(dir ${TOOLBOX} DIRECTORY)
file(GLOB includes ${dir}/*_carbon.inc)
file(COPY ${includes} DESTINATION ${WORK})
execute_process(COMMAND ${PYTHON} -I ${CHECK} ${WORK}/cfm_toolbox.c ${CLASSIC} RESULT_VARIABLE rc OUTPUT_VARIABLE out)
if(rc EQUAL 0 OR NOT out MATCHES "_HIWindowPaintOne")
	message(FATAL_ERROR "the check accepted a list without _HIWindowPaintOne: ${out}")
endif()
