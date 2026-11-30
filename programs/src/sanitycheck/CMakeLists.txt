foreach(NAME print loops)
    add_executable(${NAME} ${NAME}.c)
    link_bare_metal(${NAME} ${LDSCRIPT})
    add_disassembly(${NAME})
endforeach()

add_executable(csr csr.S)
link_bare_metal(csr ${LDSCRIPT})
add_disassembly(csr)
