#ifndef CB_I915_H
#define CB_I915_H

/* в chip.h есть поле struct i915_gpu_controller_info gfx; raminit его не трогает */
struct i915_gpu_controller_info {
    int unused;
};

#endif
