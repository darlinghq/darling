/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Work runs with the class that was asked for, on a global queue and on one the program creates.
 * The global queue for QOS_CLASS_USER_INITIATED or DISPATCH_QUEUE_PRIORITY_HIGH used to be the background queue, and
 * created queues did not run as QOS_CLASS_USER_INTERACTIVE or QOS_CLASS_MAINTENANCE.
 */
#include <dispatch/dispatch.h>
#include <pthread/qos.h>
#include <stdio.h>
#include <string.h>

static int failures;

static qos_class_t classOfWork(dispatch_queue_t queue)
{
	__block qos_class_t ran = QOS_CLASS_UNSPECIFIED;
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	dispatch_async(queue, ^{
		ran = qos_class_self();
		dispatch_semaphore_signal(done);
	});
	dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
	dispatch_release(done);
	return ran;
}

static void checkGlobal(intptr_t identifier, qos_class_t expected, const char *label)
{
	dispatch_queue_t queue = dispatch_get_global_queue(identifier, 0);
	qos_class_t ran = classOfWork(queue);
	int ok = ran == expected && strcmp(dispatch_queue_get_label(queue), label) == 0;
	printf("%s queue %ld: %s, ran as %#x\n", ok ? "PASS" : "FAIL", (long)identifier, dispatch_queue_get_label(queue), ran);
	failures += !ok;
}

static void checkCreated(qos_class_t class)
{
	dispatch_queue_t queue = dispatch_queue_create("created", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, class, 0));
	qos_class_t ran = classOfWork(queue);
	dispatch_release(queue);
	printf("%s created queue %#x: ran as %#x\n", ran == class ? "PASS" : "FAIL", class, ran);
	failures += ran != class;
}

int main(void)
{
	checkGlobal(QOS_CLASS_BACKGROUND, QOS_CLASS_BACKGROUND, "com.apple.root.background-qos");
	checkGlobal(QOS_CLASS_UTILITY, QOS_CLASS_UTILITY, "com.apple.root.utility-qos");
	checkGlobal(QOS_CLASS_USER_INITIATED, QOS_CLASS_USER_INITIATED, "com.apple.root.user-initiated-qos");
	checkGlobal(QOS_CLASS_USER_INTERACTIVE, QOS_CLASS_USER_INTERACTIVE, "com.apple.root.user-interactive-qos");
	checkGlobal(DISPATCH_QUEUE_PRIORITY_HIGH, QOS_CLASS_USER_INITIATED, "com.apple.root.user-initiated-qos");
	checkGlobal(DISPATCH_QUEUE_PRIORITY_LOW, QOS_CLASS_UTILITY, "com.apple.root.utility-qos");
	checkGlobal(DISPATCH_QUEUE_PRIORITY_BACKGROUND, QOS_CLASS_BACKGROUND, "com.apple.root.background-qos");
	checkCreated((qos_class_t)0x05); // QOS_CLASS_MAINTENANCE, in no public header
	checkCreated(QOS_CLASS_BACKGROUND);
	checkCreated(QOS_CLASS_UTILITY);
	checkCreated(QOS_CLASS_DEFAULT);
	checkCreated(QOS_CLASS_USER_INITIATED);
	checkCreated(QOS_CLASS_USER_INTERACTIVE);
	printf("%d failures\n", failures);
	return failures != 0;
}
