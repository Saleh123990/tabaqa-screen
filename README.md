<p align="center"><img src="docs/logo/screen.svg" width="120" alt=""></p>
<h1 align="center">طبقة للشاشة · Tabaqa Screen</h1>

<p align="center">واجهة عربية وإنجليزية، رأسية، لشاشة الطابعة ثلاثية الأبعاد<br>An upright Arabic and English interface for your 3D printer's touchscreen</p>

![](docs/screens.png)

> [!WARNING]
> **لم تُجرّب بعد على طابعة حقيقية.** اختُبرت على الكمبيوتر وعلى محاكٍ لمعالج الطابعة فقط، ولا توجد أداة تثبيت حتى الآن.
> **Not yet tried on a real printer.** Tested on a computer and an emulated printer processor only. There is no installer yet.

## بالعربية

**ما هي؟** برنامج يحل محل واجهة الشاشة في Ender-3 V3 KE. نظام Klipper نفسه لا يتغير.

**ما فيها:** تقدم الطباعة والوقت الباقي، واختيار الملفات مع صورها، والتحريك، والحرارة، وتحميل الفتيل وإخراجه، وقياس السرير، وضبط السرعة والمروحة وارتفاع الفوهة أثناء الطباعة، وزر طوارئ ظاهر دائما، وسمة داكنة وفاتحة.

**ما تحتاجه:** طابعة Ender-3 V3 KE مفتوحة الصلاحيات (root) وعليها Moonraker.

**ما ستفقده من واجهة Creality:** إعداد الواي فاي من الشاشة، والسحابة، والفحص الذاتي.

**التثبيت:** تضاف الخطوات هنا، مع طريقة إرجاع الواجهة الأصلية، بعد التجربة على طابعة حقيقية.

## English

**What it is.** A replacement for the screen interface of the Ender-3 V3 KE. It draws straight to the screen with LVGL and talks to Moonraker on the printer itself. Klipper is not changed.

**You need** a rooted Ender-3 V3 KE with Moonraker. **You lose** Creality's own Wi-Fi setup, cloud and self-test pages.

**Installing.** The steps, and the way back to the original interface, are added here once it has run on a real printer.

### Build and test

    git clone --depth 1 --branch v9.6.1 https://github.com/lvgl/lvgl
    git clone --depth 1 --branch v1.7.18 https://github.com/DaveGamble/cJSON cjson
    python3 -m venv venv && venv/bin/pip install ziglang==0.17.1 pillow fonttools
    venv/bin/python tools/build.py pc      # for this computer, with sanitizers
    venv/bin/python tools/build.py ke      # out/tabaqa-screen, one static file for the printer

`test/actions.py` presses every button against a pretend printer and compares the exact G-code. It uses `tools/fake_printer.py` of the Android app, looked for in `~/Projects/printer-app`.

## الرخصة / Licence

GPL-3.0-or-later. Contains LVGL and cJSON (MIT), musl (MIT), the Alexandria font and Font Awesome Free icons (SIL OFL): see `THIRD-PARTY.txt`. No code or artwork comes from other printer interfaces.

مشروع مستقل، غير تابع لشركة Creality ولا لمشروعي Klipper وMoonraker. الاستخدام على مسؤوليتك.
An independent project, not affiliated with or endorsed by Creality, Klipper or Moonraker. Their names only say what it works with. Use it at your own risk.
