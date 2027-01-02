/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 */
#pragma once

#include <postgres.h>

#include <miscadmin.h>
#include <storage/bufmgr.h>
#include <storage/lwlock.h>

static inline void
tp_error_cleanup_rehold_interrupts(void)
{
	if (InterruptHoldoffCount == 0)
		HOLD_INTERRUPTS();
}

static inline void
tp_error_cleanup_lwlock_release(LWLock *lock)
{
	tp_error_cleanup_rehold_interrupts();
	LWLockRelease(lock);
}

static inline void
tp_error_cleanup_unlock_release_buffer(Buffer buffer)
{
	if (!BufferIsLocal(buffer))
		tp_error_cleanup_rehold_interrupts();
	UnlockReleaseBuffer(buffer);
}
