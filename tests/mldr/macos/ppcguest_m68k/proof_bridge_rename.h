/* Forced into cfm_m68k_stub.c when the host test (proof_native.c) builds it: the wrapper's eleven calls of the provider shim go
   to proof_bridge.c, which does what the bridge does for a guest: the out values come back as the guest's own words. */
#define m68kb_create proof_bridge_create
#define m68kb_set_time_zone proof_bridge_set_time_zone
#define m68kb_run proof_bridge_run
#define m68kb_destroy proof_bridge_destroy
#define m68kb_fault_address proof_bridge_fault_address
#define m68kb_set_address_bits proof_bridge_set_address_bits
#define m68kb_set_stub proof_bridge_set_stub
#define m68kb_trace_enabled proof_bridge_trace_enabled
#define m68kb_trace_set_lowmem_map proof_bridge_trace_set_lowmem_map
#define m68kb_trace_set_traps proof_bridge_trace_set_traps
#define m68kb_clock_sync proof_bridge_clock_sync
