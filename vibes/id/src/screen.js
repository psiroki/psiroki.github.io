// Keeping the screen on, and using all of it.

/** Call the result every frame. Phones would go to sleep when steered by tilting only. */
export function createWakeLock() {
  let wanted = false, lock = null;
  return async (on) => {
    if (on === wanted) return;
    wanted = on;
    try {
      if (!on) {
        const old = lock;
        lock = null;
        await old?.release();
        return;
      }
      const next = await navigator.wakeLock?.request('screen');
      // It may have been paused again while waiting.
      if (wanted && !lock) lock = next;
      else await next?.release();
    } catch { /* not allowed, for example on low battery */ }
  };
}

const root = document.documentElement;

export const fullscreen = {
  supported: !!(document.fullscreenEnabled && root.requestFullscreen), // not on iPhones
  get on() { return !!document.fullscreenElement; },

  async toggle() {
    try {
      if (document.fullscreenElement) return await document.exitFullscreen();
      await root.requestFullscreen({ navigationUI: 'hide' });
      // Or tilting would turn the picture round.
      await screen.orientation?.lock?.(innerWidth > innerHeight ? 'landscape' : 'portrait');
    } catch { /* computers can't lock the orientation */ }
  },
};
