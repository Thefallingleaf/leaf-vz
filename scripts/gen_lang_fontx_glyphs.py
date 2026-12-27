"""Rebuild the 18 v2 additions in new copies of all six CN V2 font atlases.

The original CJK glyphs keep their records and texture blocks. The 18
unused Latin-1 slots U+00E0..U+00F1 are repurposed. Requires Windows
SimSun, YaHei and Pillow. Only writes to a new output directory.
"""

from argparse import ArgumentParser
from pathlib import Path
import struct
from PIL import Image, ImageFont, ImageDraw

parser = ArgumentParser(description=__doc__)
parser.add_argument("source", type=Path, help="unmodified CN V2 font directory")
parser.add_argument("output", type=Path, help="new directory for BIN/DDS pairs")
args = parser.parse_args()
SRC, OUT = args.source.resolve(strict=True), args.output.resolve()
if OUT == SRC or SRC in OUT.parents:
    parser.error("choose an output directory outside the source")
OUT.mkdir(parents=True, exist_ok=False)
missing='伸例初刷容局恢指文月洪窗素血语针钉默'
assert len(missing)==18
cands = range(0xe0, 0xf2)
assert len(cands)==len(missing)
specs={1:('simsun.ttc',0,13),2:('simsun.ttc',0,13),3:('msyhbd.ttc',0,36),4:('simsun.ttc',0,14),5:('msyh.ttc',0,17),6:('msyhbd.ttc',0,20)}
# v2: match each fontx set's average ink coverage (stroke/alpha calibrated).
stroke={1:1,2:1,3:0,4:0,5:0,6:0}
alpha={1:0.59,2:0.83,3:1.0,4:1.0,5:1.0,6:1.0}

for k in range(1,7):
    binp, ddsp = SRC / f'font{k}.bin', SRC / f'font{k}.dds'
    b, raw = bytearray(binp.read_bytes()), bytearray(ddsp.read_bytes())
    with Image.open(ddsp) as im:
        W, H = im.size
    assert b[:4] != b'DDS ' and len(b)==24+1543*18
    assert raw[:4]==b'DDS ' and raw[84:88]==b'DXT3' # DXT3
    recs=[list(struct.unpack_from('<9H',b,24+i*18)) for i in range(1543)]
    # occupancy blocks from original glyph rects
    BW=W//4; BH=H//4
    occ=bytearray(BW*BH)
    for r in recs:
        x,y,w,h=r[5],r[7],r[1],r[3]
        for by in range(y//4,(y+h+3)//4):
            for bx in range(x//4,(x+w+3)//4): occ[by*BW+bx]=1
    # target sizes follow CN's CJK metrics
    tw={1:12,2:13,3:36,4:13,5:15,6:20}[k]; th={1:12,2:12,3:41,4:19,5:20,6:22}[k]
    bwk=(tw+3)//4; bhk=(th+3)//4
    fn,idx,size=specs[k]; font=ImageFont.truetype(fn,size,index=idx)
    for j,ch in enumerate(missing):
        ci=next(i for i,r in enumerate(recs) if r[0]==cands[j])
        # allocate block-aligned free slot (scan from top to bottom, rows aligned)
        found=None
        for by0 in range(0,BH-bhk+1):
            # prevent scanning per block y for every char too slow? BW ~448, okay 18*... fine
            for bx0 in range(0,BW-bwk+1):
                ok=True
                for by in range(by0,by0+bhk):
                    row=occ[by*BW+bx0:by*BW+bx0+bwk]
                    if any(row): ok=False; break
                if ok: found=(bx0,by0); break
            if found: break
        assert found
        x=found[0]*4; y=found[1]*4
        for by in range(found[1],found[1]+bhk):
            for bx in range(found[0],found[0]+bwk): occ[by*BW+bx]=1
        # render centered in target cell
        tmp=Image.new('L',(max(tw,size*2),max(th,size*2)),0)
        ImageDraw.Draw(tmp).text((0,0),ch,font=font,fill=255,stroke_width=stroke[k],stroke_fill=255)
        bb=tmp.getbbox(); assert bb
        glyph=tmp.crop(bb); gw,gh=glyph.size
        # no stretching: keep size-aspect; center within cell. If slightly larger, scale down to fit.
        if gw>tw or gh>th:
            sc=min(tw/gw,th/gh); glyph=glyph.resize((max(1,round(gw*sc)),max(1,round(gh*sc))),Image.Resampling.LANCZOS)
        cell=Image.new('L',(tw,th),0); cell.paste(glyph,((tw-glyph.width)//2,(th-glyph.height)//2))
        if alpha[k]!=1.0: cell=cell.point(lambda v: int(v*alpha[k]))
        # write alpha blocks for the allocated aligned rect
        for by in range(found[1],found[1]+bhk):
            for bx in range(found[0],found[0]+bwk):
                vals=[]
                for yy in range(4):
                    for xx in range(4):
                        px=bx*4+xx-x; py=by*4+yy-y
                        v=cell.getpixel((px,py)) if (0<=px<tw and 0<=py<th) else 0
                        vals.append(min(15,max(0,round(v/17))))
                ab=bytearray(8)
                for i,v in enumerate(vals): ab[i//2] |= v << (4*(i%2))
                bo=(by*BW+bx)*16
                raw[128+bo:128+bo+8]=ab
                raw[128+bo+8:128+bo+16]=b'\xff\xff\x00\x00\x00\x00\x00\x00'
        # update record
        recs[ci][0]=ord(ch); recs[ci][1]=tw; recs[ci][3]=th; recs[ci][5]=x; recs[ci][7]=y
        print(' ',ch,'slot U+%04X'%cands[j],'->',x,y,'src bbox',bb,glyph.size)
    # write bin
    pos=0
    for r in recs: struct.pack_into('<9H',b,24+pos*18,*r); pos+=1
    (OUT / f'font{k}.bin').write_bytes(b)
    (OUT / f'font{k}.dds').write_bytes(raw)
    print('wrote',k,'dds',len(raw))
