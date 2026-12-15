"""Frame-accurate screenshot sequence recording and optional MP4 encoding.

Captures one PNG every ``every`` frames over a span of ``frames`` presented
frames using the harness ``pause`` / ``screenshot`` / ``step`` protocol so no
frames are dropped while BMP-to-PNG conversion runs on the host. Restores the
game's prior paused/running state on exit or error.

Standard library only; Python 3.9+ compatible.
"""
from __future__ import annotations

from datetime import datetime, timezone
import os
from pathlib import Path
import shutil
import subprocess
from typing import Any

from . import paths as harness_paths
from . import png as default_png

_REPO_ROOT = Path(__file__).resolve().parents[3]
_DEFAULT_RECORDINGS_DIR = _REPO_ROOT / "build" / "harness" / "recordings"
_FRAME_PATTERN = "frame_%06d.png"
_MP4_CODECS = ("libx264", "libopenh264", "mpeg4")


def _default_out_dir() -> Path:
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S_%fZ")
    return (_DEFAULT_RECORDINGS_DIR / f"rec_{stamp}").resolve()


def _detect_fps(client: Any, every: int) -> float:
    base_fps = 30.0
    try:
        reply = client.request("var_get", name="fps_limit")
        val = reply.get("value")
        if isinstance(val, int) and not isinstance(val, bool):
            if val > 0:
                base_fps = float(val)
            elif val == 0:
                base_fps = 60.0
    except Exception:
        pass
    return round(max(1.0, base_fps / float(every)), 3)


def encode_mp4(
    frame_dir: str | os.PathLike[str],
    *,
    pattern: str = _FRAME_PATTERN,
    mp4_path: str | os.PathLike[str] | None = None,
    fps: float = 30.0,
    ffmpeg_bin: str | None = None,
) -> tuple[str | None, str | None]:
    """Encode numbered PNG frames in ``frame_dir`` into an MP4 via ``ffmpeg``.

    Returns ``(mp4_abs_path, None)`` on success, or ``(None, skip_message)``
    when ``ffmpeg`` is not found on ``PATH``. Raises ``RuntimeError`` if
    ``ffmpeg`` is present but encoding fails.
    """
    if fps <= 0:
        raise ValueError(f"fps must be > 0, got {fps!r}")

    ffmpeg_exe = ffmpeg_bin if ffmpeg_bin is not None else shutil.which("ffmpeg")
    if not ffmpeg_exe:
        return None, "ffmpeg not found on PATH; skipped MP4 encoding (PNG frames kept)"

    in_dir = Path(frame_dir).resolve()
    out_mp4 = Path(mp4_path).resolve() if mp4_path is not None else (in_dir / "recording.mp4")
    out_mp4.parent.mkdir(parents=True, exist_ok=True)
    input_spec = str(in_dir / pattern)

    last_err = ""
    for codec in _MP4_CODECS:
        cmd = [
            ffmpeg_exe,
            "-y",
            "-hide_banner",
            "-loglevel",
            "error",
            "-framerate",
            f"{fps:g}",
            "-start_number",
            "0",
            "-i",
            input_spec,
            "-vf",
            "pad=ceil(iw/2)*2:ceil(ih/2)*2",
            "-c:v",
            codec,
            "-pix_fmt",
            "yuv420p",
            "-movflags",
            "+faststart",
            str(out_mp4),
        ]
        try:
            proc = subprocess.run(
                cmd,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                check=False,
            )
        except FileNotFoundError:
            return None, "ffmpeg not found on PATH; skipped MP4 encoding (PNG frames kept)"

        if proc.returncode == 0 and out_mp4.is_file():
            return str(out_mp4), None

        last_err = (proc.stderr or proc.stdout or f"exit code {proc.returncode}").strip()
        # Only fall through to another codec if the encoder itself is unavailable.
        low = last_err.lower()
        if "unknown encoder" not in low and "encoder" not in low:
            break

    raise RuntimeError(f"ffmpeg failed to encode {out_mp4}: {last_err}")


def _capture_one_png(
    client: Any,
    png_path: Path,
    *,
    timeout_ms: int,
    png_mod: Any,
) -> dict[str, Any]:
    bmp_path = Path(f"{png_path}.tmp.bmp")
    actual_bmp = str(bmp_path)
    try:
        reply = client.request(
            "screenshot",
            path=harness_paths.to_game_path(str(bmp_path)),
            timeout_ms=timeout_ms,
        )
        if not os.path.exists(actual_bmp):
            reported = reply.get("path")
            if isinstance(reported, str) and reported:
                cand = harness_paths.to_host_path(reported)
                if os.path.exists(cand):
                    actual_bmp = cand
        png_mod.bmp_to_png(actual_bmp, str(png_path))
        return reply
    finally:
        for p in {str(bmp_path), actual_bmp}:
            try:
                os.remove(p)
            except OSError:
                pass


def _advance_paused_frames(
    client: Any,
    cur_frame: int | None,
    delta_frames: int,
    *,
    timeout_ms: int,
) -> None:
    """Advance ``delta_frames`` presented frames while paused."""
    if delta_frames <= 0:
        return
    if cur_frame is None:
        client.request("step", ticks=delta_frames, timeout_ms=timeout_ms)
        return

    target = cur_frame + delta_frames
    stalled = 0
    while cur_frame < target:
        step_reply = client.request(
            "step",
            ticks=max(1, target - cur_frame),
            timeout_ms=timeout_ms,
        )
        new_frame = step_reply.get("frame")
        if isinstance(new_frame, int) and new_frame > cur_frame:
            cur_frame = new_frame
            stalled = 0
        else:
            stalled += 1
            if stalled >= 5:
                # Loading / FMV loop where many ticks pass per presented frame.
                client.request("resume")
                try:
                    w = client.request("wait", until_frame=target, timeout_ms=timeout_ms)
                    if w.get("timed_out"):
                        raise RuntimeError(
                            f"timed out waiting for frame {target} (at frame={w.get('frame')})"
                        )
                finally:
                    client.request("pause", timeout_ms=timeout_ms)
                return


def record_frames(
    client: Any,
    *,
    frames: int,
    every: int = 1,
    out_dir: str | os.PathLike[str] | None = None,
    mp4: bool = False,
    fps: float | None = None,
    timeout_ms: int = 10000,
    png_mod: Any | None = None,
    ffmpeg_bin: str | None = None,
) -> dict[str, Any]:
    """Record a frame-accurate PNG sequence every ``every`` frames over ``frames`` frames."""
    if isinstance(frames, bool) or not isinstance(frames, int) or frames < 1:
        raise ValueError(f"frames must be an integer >= 1, got {frames!r}")
    if isinstance(every, bool) or not isinstance(every, int) or every < 1:
        raise ValueError(f"every must be an integer >= 1, got {every!r}")
    if fps is not None and (isinstance(fps, bool) or not isinstance(fps, (int, float)) or fps <= 0):
        raise ValueError(f"fps must be a positive number, got {fps!r}")
    if isinstance(timeout_ms, bool) or not isinstance(timeout_ms, int) or timeout_ms < 1:
        raise ValueError(f"timeout_ms must be an integer >= 1, got {timeout_ms!r}")

    eff_png = png_mod if png_mod is not None else default_png
    target_dir = Path(out_dir).resolve() if out_dir is not None else _default_out_dir()
    target_dir.mkdir(parents=True, exist_ok=True)

    status = client.request("status")
    if status.get("can_shoot") is False:
        raise RuntimeError("screenshots are not available (headless / can_shoot=false)")
    was_paused = bool(status.get("paused"))

    eff_fps = float(fps) if fps is not None else _detect_fps(client, every)
    num_shots = (frames + every - 1) // every

    captured_paths: list[str] = []
    first_frame: int | None = None
    last_frame: int | None = None
    width: int | None = None
    height: int | None = None

    paused_here = False
    try:
        if not was_paused:
            client.request("pause", timeout_ms=timeout_ms)
            paused_here = True

        for idx in range(num_shots):
            png_path = target_dir / (_FRAME_PATTERN % idx)
            reply = _capture_one_png(
                client,
                png_path,
                timeout_ms=timeout_ms,
                png_mod=eff_png,
            )
            captured_paths.append(str(png_path))
            fnum = reply.get("frame")
            if isinstance(fnum, int):
                if first_frame is None:
                    first_frame = fnum
                last_frame = fnum
            if width is None and isinstance(reply.get("width"), int):
                width = reply["width"]
            if height is None and isinstance(reply.get("height"), int):
                height = reply["height"]

            if idx + 1 < num_shots and every > 1:
                _advance_paused_frames(
                    client,
                    fnum if isinstance(fnum, int) else None,
                    every - 1,
                    timeout_ms=timeout_ms,
                )
    finally:
        if paused_here:
            try:
                client.request("resume")
            except Exception:
                pass

    mp4_path: str | None = None
    mp4_skipped = False
    note: str | None = None
    if mp4:
        mp4_path, note = encode_mp4(
            target_dir,
            pattern=_FRAME_PATTERN,
            fps=eff_fps,
            ffmpeg_bin=ffmpeg_bin,
        )
        if mp4_path is None:
            mp4_skipped = True

    result: dict[str, Any] = {
        "ok": True,
        "out_dir": str(target_dir),
        "frames_requested": frames,
        "every": every,
        "count": len(captured_paths),
        "width": width,
        "height": height,
        "first_frame": first_frame,
        "last_frame": last_frame,
        "fps": eff_fps,
        "frames": captured_paths,
        "mp4": mp4_path,
    }
    if mp4_skipped:
        result["mp4_skipped"] = True
    if note is not None:
        result["note"] = note
    return result
