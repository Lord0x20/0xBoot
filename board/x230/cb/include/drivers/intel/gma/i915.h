#ifndef CB_I915_H
#define CB_I915_H

/* chip.h has a struct i915_gpu_controller_info gfx field; raminit never touches it */
struct i915_gpu_controller_info {
    int unused;
};

#endif
