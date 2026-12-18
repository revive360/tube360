// Trecho do xsdk original (src/present.c) que o patch v10 toca: fixture de tests/guide/patch_test.py. Não compila sozinho.
// Runs in the kernel's interrupt handling, twice a frame; it only reads registers, flips and counts.
static void on_interrupt(uint32_t source, void *context)
{
	/* ... corpo do callback ... */
}

void xsdk_present_end(void)
{
	assert(present.open);
	const uint32_t frame = present.queued;
	const uint32_t index = frame % present.buffer_count;
	Shown *const shown = &present.shown[frame % QUEUE_SLOTS];
	*shown = (Shown){ .address = present.addresses[index], .size = present.own_size };
	GpuSurface system;
	if (xsdk_gpu_swap(present.buffers[index], present.width, present.height, &system)) {
		if (present.sized) {
			shown->address = system.address;
			shown->system = true;
			(void)xsdk_display_plan(system.width, system.height, system.pitch, &shown->size);
			present.system_frames = present.system_frames + 1;
		} else if (!present.unshown_logged) {
			present.unshown_logged = true;
			xsdk_log_write("present: XAM's %ux%u surface can't show on the kernel's display mode, so the Guide doesn't",
				(unsigned)system.width, (unsigned)system.height);
		}
	}
	present.fences[frame % QUEUE_SLOTS] = xsdk_gpu_fence();
	// Publish the fence before the count the callback reads.
	__asm__ volatile("lwsync" ::: "memory");
	present.queued = frame + 1;
}
