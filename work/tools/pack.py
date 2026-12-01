# pack.py prepare|finish WORK: the player car's HD pack from the exported textures.
# prepare: WORK/car-in (colour, bled under the key) and WORK/car-mask (the key as black and white) for the upscaler.
# finish:  the upscaled pair joined as WORK/tex-world-4x/NAME.png, alpha 0 or 255 along the smoothed outline.
import multiprocessing, pathlib, re, sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))
import png

# the Piranha's body (all paint jobs and damage states) and tyres, the cockpit's 3D art, wheel, arms, dials and panels
WANTED = re.compile(r"(pp\d|wa(11|1a|31|3a)|zswls|z[hs][rl]45|zdash|zcbh|zbar_$|zbk_$|zbks_$|zcm_$|zcme$|zdde$|zdue$|zgear|"
                    r"zmiri|znbe$|zneedle6$|zrge$|zspeedo6$|zsy_$|zsye$|ztach6$|ztge$|zwpe$)")
work = pathlib.Path(sys.argv[2])


def prepare(p):
    w, h, a = png.read(p)
    mask = bytearray(b"\xff" * (w * h * 4))
    keyed = any(v < 128 for v in a[3::4])
    if keyed:
        for k in range(3): mask[k::4] = bytes(255 if v >= 128 else 0 for v in a[3::4])
        png.write(work / "car-mask" / p.name, w, h, mask)
        png.bleed(w, h, a)
    a[3::4] = b"\xff" * (w * h)
    png.write(work / "car-in" / p.name, w, h, a)
    return keyed


def finish(p):
    w, h, a = png.read(p)
    mask = work / "mask-x4" / p.name
    if mask.exists():
        mw, mh, m = png.read(mask)
        assert (mw, mh) == (w, h), p
        a[3::4] = bytes(255 if v >= 128 else 0 for v in m[0::4])
    else:
        a[3::4] = b"\xff" * (w * h)
    png.write(work / "tex-world-4x" / p.name, w, h, a)
    return mask.exists()


if __name__ == "__main__":
    with multiprocessing.Pool() as pool:
        if sys.argv[1] == "prepare":
            for d in ("car-in", "car-mask"): (work / d).mkdir()
            files = [p for p in sorted((work / "all").glob("*.png")) if WANTED.match(p.stem)]
            keyed = pool.map(prepare, files)
        else:
            (work / "tex-world-4x").mkdir()
            files = sorted((work / "up-x4").glob("*.png"))
            keyed = pool.map(finish, files)
    print(len(files), "textures,", sum(keyed), "with cut-out outlines")
