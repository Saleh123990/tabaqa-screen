"""Logo ideas for Tabaa: writes one SVG per idea and a page that shows them all."""
import math
N, G, L, S = "#131930", "#F0B429", "#B9C7FF", "#5CCBBC"
bar = lambda x, y, w, c, h=11: f'<rect x="{x-w/2:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h}" rx="{h/2}" fill="{c}"/>'
ln = lambda d, c, w=20: f'<path d="{d}" fill="none" stroke="{c}" stroke-width="{w}" stroke-linecap="round" stroke-linejoin="round"/>'
noz = lambda x, y, c, k=1: f'<path d="M{x-20*k} {y-34*k}h{40*k}v{16*k}l{-13*k} {18*k}h{-14*k}l{-13*k} {-18*k}z" fill="{c}" stroke="{c}" stroke-width="5" stroke-linejoin="round"/>'
vase = "".join(bar(100, 158 - i * 16, [70, 92, 104, 98, 80, 58, 50, 62][i], G if i == 7 else L) for i in range(8))
ta = noz(76, 58, L) + ln("M76 72V152", G) + ln("M34 152H128C158 152 170 138 166 120C160 96 118 98 76 152", L)
finger = "".join(ln(f"M{100-r} {150 - (4-i)*3}V{100}A{r} {r} 0 0 1 {100+r} {100}V{150 - (4-i)*3}", G if i == 0 else L, 11) for i, r in enumerate((8, 27, 46, 65)))
def iso(y, c, o=1): return f'<path d="M100 {y-32}L160 {y}L100 {y+32}L40 {y}z" fill="{c}" stroke="{N}" stroke-width="7" stroke-linejoin="round" opacity="{o}"/>'
cube = "".join(iso(y, c) for y, c in ((140, "#6F80C4"), (118, "#93A4E6"), (96, L), (72, G)))
drop = noz(100, 82, L, 1.35) + bar(100, 92, 46, G, 13) + bar(100, 113, 82, L, 13) + bar(100, 134, 112, L, 13) + bar(100, 155, 96, L, 13)
A = [("1", "المزهرية", "الشعار الحالي بعد تهذيبه", vase), ("2", "حرف الطاء", "الفوهة تنزل خيطا يرسم ط", ta), ("3", "البصمة", "طبعة = أثر، وخطوطها طبقات", finger), ("4", "المكعب", "طبقات فوق بعضها", cube), ("5", "الفوهة", "تطبع الطبقة الأخيرة الآن", drop)]
svg = lambda b, bg=N: f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 200 200"><rect width="200" height="200" rx="46" fill="{bg}"/>{b}</svg>'
light = lambda b: svg(b.replace(N, "#fff").replace(L, "#1D2B5E").replace(G, "#E09A00"), "#fff")
cards = "".join(f'<div class=c><div class=b>{svg(b)}</div><div class=r><i>{svg(b)}</i><i class=t>{svg(b)}</i><i>{light(b)}</i></div><h2>{n}. {t}</h2><p>{d}</p></div>' for n, t, d, b in A)
for n, t, d, b in A: open(f"logo-{n}.svg", "w").write(svg(b))
word = f'<div class="c"><div class="b w"><span>طبعة</span></div><h2>6. الكلمة نفسها</h2><p>الاسم مقطوع إلى طبقات، يصلح بجانب أي رمز</p></div>'
open("logos.html", "w").write(f'''<html dir=rtl><meta charset=utf8><style>@font-face{{font-family:A;src:url(../../fonts/alexandria.ttf);font-weight:100 900}}*{{margin:0;box-sizing:border-box}}body{{font-family:A;background:#DDE3F1;color:#161D36;padding:44px;width:1200px;display:grid;grid-template-columns:repeat(3,1fr);gap:40px 36px}}.b svg{{width:240px;display:block}}.b{{height:240px}}.r{{display:flex;gap:14px;align-items:center;margin-top:16px;height:64px}}.r i{{width:64px}}.r .t{{width:32px}}h2{{font-size:23px;margin-top:14px}}p{{font-size:16px;color:#4F5A7A;margin-top:4px}}.w{{height:320px;background:{N};border-radius:46px;display:grid;place-items:center}}.w span{{font-size:98px;font-weight:800;line-height:1.5;color:transparent;-webkit-background-clip:text;background-clip:text;background-image:repeating-linear-gradient(transparent 0 3px,{N} 3px 3px,transparent 3px 3px),linear-gradient({G} 0 38%,{L} 38%);-webkit-mask:repeating-linear-gradient(#000 0 10px,transparent 10px 13px)}}</style>{cards}{word}</html>''')
