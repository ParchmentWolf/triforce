"""WriteTexels writes the game's memory at once with the render thread (gpu/vk/vk_replay.cpp write_texels; no game, no GPU).

(Triforce, 12-30.) Each WriteTexels emptied the render thread's queue and waited for all GPU work before its copy, on the
game's thread. With the render thread the texels now go in at once and their bookkeeping is a render-thread job, in order
with the submits. Where a write-back ever reached the texture's pages, or a GPU-drawn texture was ever listed there, the
old waits stay: an older copy of those pages could be written back over the new texels.

Reads the source: the no-wait path asks both marks before it copies, copies without the bookkeeping, queues the job only
when something was copied, and returns before the waits; the switch turns it off; the job takes replay_mu and does the
bookkeeping; texture_read_texels does it inline unless told not to.

    python -I -B tests/test_texels_no_wait.py
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def check(ok, why):
    if not ok:
        raise SystemExit("FAIL: " + why)


def body(text, head):
    at = text.find(head)
    check(at >= 0, "not found: " + head)
    end = text.find("\n}\n", at)
    check(end > at, "no end: " + head)
    return text[at:end]


def in_order(text, needles, what):
    at = 0
    for n in needles:
        i = text.find(n, at)
        check(i >= 0, "%s: %r missing or out of order" % (what, n))
        at = i + len(n)


def main():
    replay = (ROOT / "gpu/vk/vk_replay.cpp").read_text(encoding="utf-8")
    tex = (ROOT / "gpu/vk/vk_texture.cpp").read_text(encoding="utf-8")
    hdr = (ROOT / "gpu/vk/vk_texture.h").read_text(encoding="utf-8")

    wt = body(replay, "void write_texels(const nvn_tex* t,")
    in_order(wt, ['getenv("RX_VK_TEXELS_NO_WAIT")', "async_on();",
                  "if (no_wait && t && t->gpu && !memory_writeback_marked(host->gpu_guest(t->gpu), t->L.size) &&",
                  "!texture_gpu_written_marked(t->gpu, t->L.size)) {",
                  "if (texture_read_texels(t, level, layer0, r, const_cast<uint8_t*>(src), row, img, true, false)) texels_written_job(t);",
                  "return;",
                  "wait_queue_empty();", "wait_value(pushed.load());", "std::lock_guard lk(replay_mu);",
                  "texture_read_texels(t, level, layer0, r, const_cast<uint8_t*>(src), row, img, true);"],
             "write_texels: the no-wait path and the waits after it")

    job = body(replay, "void texels_written_job(const nvn_tex* t) {")
    in_order(job, ["Job j{JOB_TEXELS_WRITTEN};", "j.tex = *t, j.has_tex = true;", "enqueue(std::move(j));"],
             "texels_written_job")
    case = replay[replay.index("case JOB_TEXELS_WRITTEN: {"):]
    case = case[:case.index("break;")]
    in_order(case, ["std::lock_guard lk(replay_mu);", "texture_texels_written(&j.tex);"], "the job's case")

    rt = body(tex, "bool texture_read_texels(const nvn_tex* t,")
    check("if (write && bookkeeping) texture_texels_written(t);" in rt and rt.rstrip().endswith("return true;"),
          "texture_read_texels: the bookkeeping inline unless told not to, true once copied")
    tw = body(tex, "void texture_texels_written(const nvn_tex* t) {")
    in_order(tw, ["guest_cpu_wrote(t->gpu, t->L.size);", "memory_stamp(guest, t->L.size);",
                  "it->second->gpu_written = false, it->second->checked_epoch = 0;"], "texture_texels_written")
    check("uint64_t row, uint64_t img, bool write, bool bookkeeping = true);" in hdr,
          "vk_texture.h: texture_read_texels' bookkeeping defaults to inline")
    print("texels_no_wait: all passed")


if __name__ == "__main__":
    main()
