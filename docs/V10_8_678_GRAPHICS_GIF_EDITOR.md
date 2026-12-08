# V10.8.678 — GIF import and compact broadcast graphics editor

- Animated GIF upload is binary POST /api/graphics/import-gif, decoded on server; no ImageDecoder, HTTPS secure-context dependency or external tools. Same-origin authenticated panel only; API keys denied, existing CSRF gate, explicit header, 4 MiB authenticated body cap.
- GIF87a/89a, global/local palettes, transparency, interlace, frame delays and disposal 2/3. Bounds: 2048x2048 logical dimensions, 60 frames, 32 Mi logical pixel-frames, 512 KiB decoded RGBA per channel after downscale. Invalid files fail without saving. Existing PNG/JPEG and sequence path unchanged. Looping is existing runtime policy; preview still shows first frame.
- Compact two-column modal, 11px controls, responsive single-column fallback. Select blue logo or red removal mask, drag inside rectangle, resize via four corners. Percent fields synchronized, constrained to frame and existing 1–50% size. Pointer capture supports mouse/touch/pen on current browsers.
- Preview is a layout diagram, not live receiver video. No changes to graphics renderer, CBR/VBR, PCR, Billing or encoder policy.
- Regression tests: two-frame GIF with distinct colors and delays, truncated and invalid GIF rejection, authenticated/unauthenticated upload limits. Hardware and browser integration tests required.
