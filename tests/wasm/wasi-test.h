/*
 * Copyright (c) 2026 Apple Inc. All rights reserved.
 *
 * @APPLE_APACHE_LICENSE_HEADER_START@
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * @APPLE_APACHE_LICENSE_HEADER_END@
 */

/*
 * Shared helpers for the focused WASI tests.
 */
#ifndef WASI_TEST_H
#define WASI_TEST_H

#include <dispatch/dispatch.h>
#include <dispatch/private.h>
#include <stdbool.h>
#include <stdint.h>

// the uptime clock, in nanoseconds
static inline uint64_t
wasi_test_now_ns(void)
{
	return dispatch_time(DISPATCH_TIME_NOW, 0);
}

static inline void
wasi_test_ignore_turn(void *context)
{
	(void)context;
}

/*
 * A blocking wait runs no queued work. So a test that does not end in
 * dispatch_main() acts as the host event loop: this runs drain steps until no
 * work is runnable. It does not wait for a timer or an event source.
 */
static inline void
wasi_test_pump(void)
{
	static bool registered;
	if (!registered) {
		registered = true;
		_dispatch_wasi_event_loop_set_scheduler(wasi_test_ignore_turn, NULL);
	}
	while (_dispatch_wasi_event_loop_perform(64, true)) {
	}
}

/*
 * Pumps until the semaphore has a signal, then takes it. This also gives
 * timers and event sources time to fire. Returns nonzero when no signal
 * comes within limit_ms.
 */
static inline long
wasi_test_pump_wait(dispatch_semaphore_t semaphore, uint64_t limit_ms)
{
	uint64_t end = wasi_test_now_ns() + limit_ms * NSEC_PER_MSEC;
	for (;;) {
		wasi_test_pump();
		long result = dispatch_semaphore_wait(semaphore,
				dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_MSEC));
		if (!result || wasi_test_now_ns() >= end) return result;
	}
}

#endif /* WASI_TEST_H */
