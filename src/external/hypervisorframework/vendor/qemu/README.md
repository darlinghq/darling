# QEMU sources (reference material only)

These files are **not compiled** by anything in this repository. They are kept
as the authoritative reference for the Linux KVM userspace ABI this project
implements, in the same spirit as reading the kernel documentation.

| File | Used to confirm |
|---|---|
| `target/arm/kvm.c`, `target/arm/kvm_arm.h` | `KVM_CREATE_VM` / `KVM_ARM_VCPU_INIT` ordering, `kvm_arm_set_irq()` interrupt encoding, MPIDR → `gicr_typer` derivation |
| `accel/kvm/kvm-all.c` | `KVM_CREATE_VCPU`, `KVM_GET_VCPU_MMAP_SIZE`, `mmap(kvm_run)`, vCPU parking vs. destruction |
| `hw/intc/arm_gicv3_kvm.c` | the `KVM_DEV_ARM_VGIC_GRP_*` device attribute layout (`KVM_VGIC_ATTR`) |
| `hw/intc/arm_gic_kvm.c`, `hw/intc/arm_gicv3_its_kvm.c` | legacy vGICv2 and ITS attribute usage |
| `include/sysemu/kvm*.h` | QEMU's internal KVM API surface |
| `linux-headers/` | the KVM UAPI headers QEMU is built against |

Source: <https://gitlab.com/qemu-project/qemu> `stable-9.2`.

**License:** QEMU is GPL-2.0. Because these files are not built or linked, they
do not affect the licensing of the MIT-licensed implementation in
`../../Hypervisor/`. If you prefer the repository to contain no GPL text at
all, delete this directory — nothing in the build depends on it.
