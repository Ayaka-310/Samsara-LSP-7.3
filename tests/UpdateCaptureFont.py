"""Regenerate the existing Chinese subset with the capture-setting label glyphs.
Usage: py tests/UpdateCaptureFont.py SOURCE_VARIABLE_TTF OUTPUT_SUBSET_TTF
Requires fonttools. SOURCE is the upstream Google Fonts Noto Sans SC variable font.
"""
import sys
from pathlib import Path
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from fontTools import subset
source_path, output_path = sys.argv[1:]
existing = TTFont(output_path)
unicodes = set(existing.getBestCmap()) | set(map(ord, "防录屏水印透明度字号zako 不售卖 卖的均为圈钱实体绘制距离连线标签统计角色其他披风长度宽度摆动队伍头像敌人信息请对准生命当前无法切换角色请求已过期变化重新点击实体发光自身怪物颜色描边宽度晕范围强度距离上限显示"))
for path in (Path(__file__).resolve().parents[1]/"menu/src/main/cpp").rglob("*"):
    if path.suffix in {".cpp", ".hpp", ".h", ".inc"} and "third_party" not in path.parts:
        unicodes.update(ord(c) for c in path.read_text(encoding="utf-8",errors="ignore") if 0x3400<=ord(c)<=0x9fff)
existing.close()
font = instantiateVariableFont(TTFont(source_path), {"wght": 400}, inplace=True)
subsetter = subset.Subsetter(options=subset.Options())
subsetter.populate(unicodes=unicodes)
subsetter.subset(font)
assert unicodes.issubset(font.getBestCmap()), "Upstream font is missing required glyphs"
font.save(output_path)
print(f"Verified {len(unicodes)} glyph mappings, including capture-setting label")
