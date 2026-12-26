/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin pthread/qos.h for the private libSystem, written clean-room. */
#ifndef LS_PTHREAD_QOS_H
#define LS_PTHREAD_QOS_H

#include <sys/qos.h>
#ifndef __ASSEMBLER__
#include <sys/cdefs.h>
#include <pthread.h>

__BEGIN_DECLS

qos_class_t qos_class_self(void);
qos_class_t qos_class_main(void);
int pthread_attr_set_qos_class_np(pthread_attr_t *__attr, qos_class_t __qos_class, int __relative_priority);
int pthread_attr_get_qos_class_np(pthread_attr_t *__attr, qos_class_t *__qos_class, int *__relative_priority);
int pthread_set_qos_class_self_np(qos_class_t __qos_class, int __relative_priority);
int pthread_get_qos_class_np(pthread_t __pthread, qos_class_t *__qos_class, int *__relative_priority);

__END_DECLS
#endif

#endif
