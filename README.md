### This is a fork of [Supermedo/gowc-pc](https://github.com/Supermedo/gowc-pc) which aims to support any arbitary screen size while still maintaing good useability.

This fork would only deal with the stuff mentioned below:

| What? | [Supermedo/gowc-pc](https://github.com/Supermedo/gowc-pc) | This fork |
| --- | --- | --- |
| Aspect modes | PC Settings already had **16:9 (game)** and **Fill the screen**. Fill was designed for wider-than-16:9 displays; narrower windows effectively received no expansion. | The same modes now work against the current client aspect. Fill preserves horizontal framing and reveals more vertically on 16:10/taller windows, or reveals more horizontally on wider windows. |
| Window size | PC Settings had a separate **Window size** row, and changing render resolution could also resize the window. | The separate window-size control and its menu logic are removed. Display mode and render resolution remain available; Fill uses the actual client dimensions. |
| Output and presentation | The game could use the PS3-configured 4:3 aspect and the actual PC client aspect in its output/projection path. D3D12 presented the game across the client area. | The game output is kept at 16:9. The 16:9 mode fits that image with black bars as needed; Fill fits a gameplay image adapted to the client aspect. The PC overlay remains separately fitted to 16:9. |
| Fixed content | Movies and PC button prompts had horizontal-only compensation for wide windows. | Movie geometry and prompt mapping compensate on the appropriate axis, avoiding the prior aspect mismatch on narrower/taller displays. |
| Cutscenes | Unskippable, atleast for the regular builds | Supports holding Cross to skip. |

The 16:9 option remains the uniform 16:9 presentation. The key framing change is that Fill no longer treats a narrower-than-16:9 client as if it were 16:9: it expands the vertical view instead of cropping the sides or zooming into the scene.

## Technical Details

### Settings and window sizing

- The starting `platform::wide::factor()` returned `1` for client aspects at or below 16:9 and only returned a larger value for wider clients, capped at `4`. It now calculates `client aspect / display aspect` in either direction when Fill is selected. Invalid/small client dimensions fall back to `1`, and the result is clamped to `0.25`–`4.0`.
- In the starting PC Settings menu, **Window size** was a separate row with a fixed list of dimensions; selecting a render resolution could also resize the window. The row, size list, selection state, and associated update/reset calls have been removed. The aspect row is placed beside **Display mode**, while render resolution remains independent.
- The existing `kWideScreen` setting continues to select the aspect mode; its documented meaning now covers both narrower and wider client aspects.
- Relevant files: [pc_wide.cpp](src/platform/pc_wide.cpp), [pc_wide.h](src/platform/pc_wide.h), [pc_menu.cpp](src/platform/pc_menu.cpp), [pc_menu.h](src/platform/pc_menu.h), and [settings.h](src/platform/settings.h).

### Fixed 16:9 output and renderer presentation

- The starting `cellVideoOutConfigure` path selected 4:3 when requested by the game and otherwise 16:9. It now fixes the PC game's display aspect at 16:9. GOW1's default scene aspect is also explicitly 16:9.
- The display-buffer aspect used for projection is no longer set to the physical client aspect. Both renderer backends calculate a presentation rectangle from the selected game aspect and the current client size:
  - **16:9 (game):** fit the 16:9 image to the client and leave the remaining area black.
  - **Fill the screen:** use the client aspect for the gameplay image so the image fills the client.
- The PC overlay is still fitted separately to the centered 16:9 area. The D3D12 path also sizes its overlay rendering to that area, rather than treating the entire client as the overlay target.
- The D3D12 blit constants now use the expected eight-float layout: the presentation rectangle plus edge-UV values for the shader. The scissor is calculated from the selected presentation rectangle. This avoids sampling outside the rendered image and prevents presentation-edge smearing/border artifacts. Vulkan uses the same selected-aspect presentation and separate overlay fit.
- Relevant files: [videoout.cpp](src/sdk/videoout.cpp), [draw_list.cpp](src/gow1/render/draw_list.cpp), [gcm_state.h](src/platform/rsx/gcm_state.h), [d3d12.cpp](src/platform/rsx/d3d12.cpp), and [vulkan.cpp](src/platform/rsx/vulkan.cpp).

### Gameplay camera framing

- The starting GOW1/GOW2 camera handling widened the horizontal field of view for wide clients, but did not provide the corresponding vertical expansion for 16:10 and taller clients. Some draw projections also used the per-view or 4:3 aspect rather than the fixed PC output aspect.
- GOW1 and GOW2 now use the fixed 16:9 display aspect as their base and adjust camera-backed gameplay projections by direction:
  - Factor below `1`: expand vertical field of view while preserving horizontal framing.
  - Factor above `1`: expand horizontal field of view.
- The axis-aware adjustment is also applied to GS draw projections and the GOW2 shadow-volume projection. Camera-less views do not receive the gameplay-camera adjustment. At factor `1`, the existing 16:9 framing is retained.
- Relevant files: [GOW1 view](src/gow1/render/view.cpp), [GOW2 view](src/gow2/render/view.cpp), and [GOW2 shadow-volume projection](src/gow2/render/shadow_volume.cpp).

### Movies and PC button prompts

- The starting movie and PC prompt compensation scaled horizontally for wide Fill mode only. They now apply inverse compensation on the vertical axis when the client is narrower/taller than 16:9, and on the horizontal axis when it is wider.
- Matrix values stored in the repository's big-endian float type are read as `f32` and assigned explicitly when applying projection factors.
- Relevant files: [movie.cpp](src/engine/platform/movie.cpp) and [pc_button_icons.cpp](src/engine/engine/pc_button_icons.cpp).

### GOW2 movie skipping

- GOW2 now checks the Cross button's held duration during movie playback and ends the movie when the shared hold-to-skip helper succeeds. The timed prompt and stale-input protection match the GOW1 behavior.
- Relevant file: [movie2.cpp](src/gow2/platform/movie2.cpp).

---

> #### Vibed ? Yes.