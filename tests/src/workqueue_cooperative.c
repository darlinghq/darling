// Copyright (C) 2026 Lubos Dolezel

#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <pthread/priority_private.h>
#include <pthread/qos_private.h>
#include <pthread/tsd_private.h>
#include <pthread/workqueue_private.h>
#include <stdio.h>
#include <unistd.h>

static int report_fd;

struct worker_report {
	pthread_priority_t callback_priority;
	pthread_priority_t thread_priority;
};

static void worker(pthread_priority_t priority)
{
	const struct worker_report report = {
		.callback_priority = priority,
		.thread_priority = (pthread_priority_t)
				_pthread_getspecific_direct(_PTHREAD_TSD_SLOT_PTHREAD_QOS_CLASS),
	};
	if (write(report_fd, &report, sizeof(report)) != sizeof(report))
		_exit(2);
}

static int check_worker(int report_in, pthread_priority_t priority, int cooperative)
{
	struct pollfd event = { .fd = report_in, .events = POLLIN };
	struct worker_report report;
	if (poll(&event, 1, 5000) != 1 || read(report_in, &report, sizeof(report)) != sizeof(report)) {
		fprintf(stderr, "worker did not report its priority\n");
		return 1;
	}

	pthread_priority_t expected = priority | (cooperative ? _PTHREAD_PRIORITY_COOPERATIVE_FLAG : 0);
	if (report.callback_priority != expected || report.thread_priority != priority) {
		fprintf(stderr, "callback priority %#lx, thread priority %#lx, expected %#lx / %#lx\n",
				report.callback_priority, report.thread_priority, expected, priority);
		return 1;
	}
	return 0;
}

int main(void)
{
	int reports[2];
	if (pipe(reports) != 0)
		return 1;
	report_fd = reports[1];
	if (_pthread_workqueue_init(worker, 0, 0) != 0)
		return 1;

	pthread_priority_t priority = _pthread_qos_class_encode(QOS_CLASS_DEFAULT, 0, 0);
	if (_pthread_workqueue_add_cooperativethreads(0, priority) != EINVAL ||
			_pthread_workqueue_add_cooperativethreads(2, priority) != ENOTSUP ||
			_pthread_workqueue_add_cooperativethreads(1, 0) != EINVAL ||
			_pthread_workqueue_add_cooperativethreads(1, priority | _PTHREAD_PRIORITY_OVERCOMMIT_FLAG) != EINVAL) {
		fprintf(stderr, "unexpected result for an invalid cooperative request\n");
		return 1;
	}

	// Exercise recycling between pools and ensure the callback-only bit stays out of TSD.
	for (int i = 0; i < 128; i++) {
		if (_pthread_workqueue_add_cooperativethreads(1, priority) != 0 ||
				check_worker(reports[0], priority, 1) != 0 ||
				_pthread_workqueue_addthreads(1, priority) != 0 ||
				check_worker(reports[0], priority, 0) != 0)
			return 1;
	}

	puts("workqueue_cooperative: OK");
	return 0;
}
