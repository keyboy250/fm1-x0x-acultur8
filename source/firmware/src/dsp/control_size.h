/* Optional code sharing for main-context initialization and display formatting. */
#pragma once
#if defined(X0X_CONTROL_SIZE_PROFILE) && defined(__clang__)
#define X0X_CONTROL_SIZE __attribute__((noinline,minsize))
#else
#define X0X_CONTROL_SIZE
#endif
#ifdef X0X_CURRENT_POOL_REBALANCE
#define X0X_LIVE_CONTROL_STATE __attribute__((aligned(4)))
#else
#define X0X_LIVE_CONTROL_STATE X0X_POOL
#endif
