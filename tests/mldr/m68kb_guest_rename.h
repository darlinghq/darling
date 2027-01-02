// Forced into LaunchCFMApp's cfm_m68k*.c when a host test builds them beside the engine (tests/mldr/m68kb_cfm.c): the calls they
// make on the engine go to the guest wrapper cfm_m68k_stub.c (built as stub_m68k_*), as they do in a guest that has no engine.
#define m68k_create stub_m68k_create
#define m68k_run stub_m68k_run
#define m68k_destroy stub_m68k_destroy
#define m68k_fault_address stub_m68k_fault_address
#define m68k_set_address_bits stub_m68k_set_address_bits
#define m68k_set_stub stub_m68k_set_stub
#define m68k_trace_enabled stub_m68k_trace_enabled
#define m68k_trace_set_lowmem_map stub_m68k_trace_set_lowmem_map
#define m68k_trace_set_traps stub_m68k_trace_set_traps
