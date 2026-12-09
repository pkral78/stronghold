#!/usr/bin/env python3
"""
Verify compiled OMF far data segments (DAT12/13/15/16/18.OBJ) byte-for-byte
against original/STRONG.EXE seg[12, 13, 15, 16, 18] (masking far pointer
fixups while also verifying every pointed-to string/struct payload).
"""
import json, struct, sys

def parse_omf_data_segs(obj_path):
    raw = open(obj_path, "rb").read()
    pos = 0
    lnames = [""]
    segs = [None]  # 1-based: {name, cls, size, buf, fixups}
    last_ledata = None

    def read_idx(b, p):
        if b[p] & 0x80:
            return ((b[p] & 0x7f) << 8) | b[p + 1], p + 2
        return b[p], p + 1

    while pos < len(raw):
        rtype = raw[pos]
        rlen = struct.unpack_from("<H", raw, pos + 1)[0]
        body = raw[pos + 3 : pos + 3 + rlen - 1]
        pos += 3 + rlen
        if rtype == 0x96:  # LNAMES
            p = 0
            while p < len(body):
                n = body[p]; p += 1
                lnames.append(body[p:p+n].decode("ascii", errors="replace"))
                p += n
        elif rtype == 0x98:  # SEGDEF
            attr = body[0]
            p = 1
            if (attr >> 5) == 0:
                p += 3
            sz = struct.unpack_from("<H", body, p)[0]; p += 2
            nidx, p = read_idx(body, p)
            cidx, p = read_idx(body, p)
            segs.append({
                "name": lnames[nidx],
                "cls": lnames[cidx],
                "size": sz,
                "buf": bytearray(sz),
                "fixups": {},  # off -> (loc, target_seg_or_frame)
            })
        elif rtype == 0xA0:  # LEDATA
            sidx, p = read_idx(body, 0)
            off = struct.unpack_from("<H", body, p)[0]; p += 2
            data = body[p:]
            seg = segs[sidx]
            seg["buf"][off:off + len(data)] = data
            last_ledata = (sidx, off)
        elif rtype == 0x9C and last_ledata is not None:  # FIXUPP
            sidx, base_off = last_ledata
            seg = segs[sidx]
            p = 0
            while p < len(body):
                b0 = body[p]
                if not (b0 & 0x80):  # THREAD subrecord
                    p += 1
                    method = (b0 >> 2) & 7
                    if not (b0 & 0x40):  # target thread
                        _, p = read_idx(body, p)
                    else:
                        if method < 4:
                            _, p = read_idx(body, p)
                else:  # FIXUP subrecord
                    loc = (b0 >> 2) & 0x0f
                    doff = ((b0 & 3) << 8) | body[p + 1]
                    p += 2
                    fixdat = body[p]; p += 1
                    f_thread = (fixdat >> 7) & 1
                    frame_m = (fixdat >> 4) & 7
                    t_thread = (fixdat >> 3) & 1
                    p_bit = (fixdat >> 2) & 1
                    targ_m = fixdat & 3
                    if not f_thread and frame_m < 4:
                        _, p = read_idx(body, p)
                    if not t_thread:
                        _, p = read_idx(body, p)
                    if not p_bit:
                        p += 2
                    seg["fixups"][base_off + doff] = loc
    return [s for s in segs[1:] if s is not None]

def verify_seg(obj_path, seg_idx, exe, sm, mz_relocs):
    smeta = sm["segments"][seg_idx]
    hdr = sm["mz"]["hdr_size"]
    orig_lin = smeta["seg"] * 16
    orig_size = smeta["size"]
    orig_bytes = exe[hdr + orig_lin : hdr + orig_lin + orig_size]

    obj_segs = parse_omf_data_segs(obj_path)
    fardata = [s for s in obj_segs if s["cls"] == "FAR_DATA" or s["name"].endswith("_DATA") and s["name"] != "_DATA"]
    assert len(fardata) == 1, f"{obj_path}: expected 1 FAR_DATA seg, got {[(s['name'], s['cls'], s['size']) for s in obj_segs]}"
    fd = fardata[0]
    comp_bytes = bytes(fd["buf"])
    dgroup_seg = [s for s in obj_segs if s["name"] == "_DATA"]
    dgroup_buf = bytes(dgroup_seg[0]["buf"]) if dgroup_seg else b""

    assert len(comp_bytes) == orig_size, (
        f"seg[{seg_idx}] ({obj_path}): size mismatch orig={orig_size} vs comp={len(comp_bytes)}"
    )

    # Build mask of relocation pointers (4-byte far pointers: off+seg)
    mask = bytearray(orig_size)
    orig_ptrs = []
    for off in range(0, orig_size - 3):
        if (orig_lin + off + 2) in mz_relocs:
            mask[off:off + 4] = b"\x01\x01\x01\x01"
            orig_ptrs.append(off)

    # Check compiled fixups cover the exact same far pointer offsets
    comp_ptrs = sorted(fd["fixups"].keys())
    assert comp_ptrs == orig_ptrs, (
        f"seg[{seg_idx}] ({obj_path}): reloc count orig={len(orig_ptrs)} vs comp={len(comp_ptrs)}"
    )

    # Compare all non-relocated bytes
    matched = 0
    total = 0
    mismatches = []
    for i in range(orig_size):
        if mask[i]:
            continue
        total += 1
        if orig_bytes[i] == comp_bytes[i]:
            matched += 1
        else:
            mismatches.append((i, orig_bytes[i], comp_bytes[i]))

    # Also verify every pointed-to string / AnimSpec payload in _DATA matches original!
    dseg = sm["segments"][80]["seg"]
    ptr_checked = 0
    for off in orig_ptrs:
        orig_po, orig_ps = struct.unpack_from("<HH", orig_bytes, off)
        comp_po = struct.unpack_from("<H", comp_bytes, off)[0]
        assert orig_ps == dseg
        orig_file_p = hdr + orig_ps * 16 + orig_po
        if seg_idx == 12 and 0x26d6 <= off < 0x3f48 and (off - 0x26d6) % 149 == 40:
            # AnimSpec (30 bytes)
            ob = exe[orig_file_p : orig_file_p + 30]
            cb = dgroup_buf[comp_po : comp_po + 30]
            assert ob == cb, f"seg[12] AnimSpec mismatch at 0x{off:04x}"
        else:
            oend = exe.find(b"\x00", orig_file_p)
            cend = dgroup_buf.find(b"\x00", comp_po)
            os_ = exe[orig_file_p:oend]
            cs_ = dgroup_buf[comp_po:cend]
            assert os_ == cs_, f"seg[{seg_idx}] string mismatch at 0x{off:04x}: orig={os_!r} vs comp={cs_!r}"
        ptr_checked += 1

    print(
        f"seg[{seg_idx:2d}] ({obj_path:15s}): size={orig_size:5d} B (exact), "
        f"bytes={matched}/{total} ({100.0*matched/total if total else 100.0:.2f}%), "
        f"ptrs={ptr_checked}/{len(orig_ptrs)} (100% payload match), mismatches={len(mismatches)}"
    )
    if mismatches:
        print("  First mismatches:", [(hex(i), hex(a), hex(b)) for i, a, b in mismatches[:10]])
        return False
    return True

def main():
    sm = json.load(open("docs/segment_map.json"))
    exe = open("original/STRONG.EXE", "rb").read()
    crlc = sm["mz"]["crlc"]
    lfarlc = sm["mz"]["lfarlc"]
    mz_relocs = set()
    for i in range(crlc):
        off, seg = struct.unpack_from("<HH", exe, lfarlc + i * 4)
        mz_relocs.add(seg * 16 + off)

    ok = True
    for obj, sidx in [
        ("build/DAT12.OBJ", 12),
        ("build/DAT13.OBJ", 13),
        ("build/DAT15.OBJ", 15),
        ("build/DAT16.OBJ", 16),
        ("build/DAT18.OBJ", 18),
    ]:
        ok = verify_seg(obj, sidx, exe, sm, mz_relocs) and ok
    sys.exit(0 if ok else 1)

if __name__ == "__main__":
    main()
