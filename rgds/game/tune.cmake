# main.c maps the guest arena once, before calling any lifted function.
# Keep that base in a local across calls and writes through may_alias pointers.
# The memory accesses themselves still use the original volatile/atomic macros.
file(READ "${src}" code)
set(entry "    uint32_t eax = c->r[0]")
string(FIND "${code}" "${entry}" found)
if(found EQUAL -1)
    message(FATAL_ERROR "Unexpected lifted function layout in ${src}")
endif()
string(REPLACE "${entry}" "    uint8_t *const arena_base = MEM;\n    uint8_t *const MEM = arena_base;\n${entry}" code "${code}")
file(WRITE "${out}" "${code}")
