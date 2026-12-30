<p align="center"><img src="docs/logo/screen.svg" width="120" alt=""></p>
<h1 align="center">طبقة للشاشة · Tabaqa Screen (Beta)</h1>

<p align="center">واجهة عربية وإنجليزية، رأسية، لشاشة الطابعة ثلاثية الأبعاد<br>An upright Arabic and English interface for your 3D printer's touchscreen</p>

![](docs/screens.png)

> [!WARNING]
> **نسخة تجريبية (Beta).** جُرّبت على طابعة Ender-3 V3 KE واحدة فقط (نظام 1.1.0.17)، وطبعت بها قطعة صغيرة كاملة. قد تجد فيها أخطاء.
> - خذ نسخة احتياطية من إعدادات طابعتك قبل التثبيت.
> - لا تترك الطابعة تعمل وحدها وأنت تجرّبها، وابق قريبا من زر الكهرباء.
> - لا تثبّتها على طابعة من نوع آخر.
> - الاستخدام على مسؤوليتك، وبلا أي ضمان.

> [!WARNING]
> **Beta.** Tried on a single Ender-3 V3 KE (firmware 1.1.0.17), with one small print from start to finish. Expect mistakes.
> - Back up your printer's settings before you install it.
> - Do not leave the printer alone while you try it, and stay near the power switch.
> - Do not install it on any other printer model.
> - You use it at your own risk, without any warranty.

## بالعربية

**ما هي؟** برنامج يحل محل واجهة الشاشة في Ender-3 V3 KE. نظام Klipper نفسه لا يتغير.

**ما فيها:** تقدم الطباعة والوقت الباقي، واختيار الملفات مع صورها، والتحريك، والحرارة، وتحميل الفتيل وإخراجه، وقياس السرير، وضبط السرعة والمروحة وارتفاع الفوهة أثناء الطباعة، وزر طوارئ ظاهر دائما، وسمة داكنة وفاتحة.

**ما تحتاجه:** طابعة Ender-3 V3 KE مفتوحة الصلاحيات (root). إن لم يكن عليها Moonraker فالمثبّت يضعه تلقائيا: تنزله الطابعة من مصدره وتتحقق من بصمة كل ملف.

**ما ستفقده من واجهة Creality:** السحابة والفحص الذاتي. وتستطيع فتح واجهتها في أي وقت من صفحة الإعدادات.

**التثبيت من الجوال (الأسهل):** ثبّت [تطبيق طبقة لأندرويد](https://github.com/Saleh123990/tabaqa-android/releases)، ثم الإعدادات، ثم «تجهيز الطابعة وشاشتها». يجد الطابعة وحده أو تكتب عنوان IP، ويثبّت الواجهة أو يزيلها. فعّل Root من شاشة الطابعة أولا.

**التثبيت من الكمبيوتر:** نزّل الملف المضغوط من صفحة Releases وفكّه. ثم، والطابعة واقفة عن الطباعة، ومن جهاز فيه Linux:

    HOST=192.168.1.50 tools/install.sh           # عنوان طابعتك
    HOST=192.168.1.50 tools/install.sh remove    # الإزالة وإرجاع واجهة Creality

لا يتغير أي ملف من ملفات Creality، وإذا تعطلت طبقة ثلاث مرات ترجع الواجهة الأصلية وحدها.

**من خارج البيت (اختياري):** `tools/tailscale.sh` يضع Tailscale على الطابعة نفسها، فتصل إليها من أجهزتك أنت فقط. غيّر كلمة مرور root المعروفة قبل ذلك.

## English

**What it is.** A replacement for the screen interface of the Ender-3 V3 KE. It draws straight to the screen with LVGL and talks to Moonraker on the printer itself. Klipper is not changed.

**You need** a rooted Ender-3 V3 KE. If it has no Moonraker, the installer adds it: the printer fetches it from its source and checks the fingerprint of every file. **You lose** Creality's cloud and self-test pages; its interface can still be opened from the settings page.

**From a phone (easiest).** Install the [Tabaqa app for Android](https://github.com/Saleh123990/tabaqa-android/releases), then Settings, "Printer setup and its screen". It finds the printer or takes a typed IP address, and installs or removes the interface. Turn on Root on the printer first.

**From a computer.** Download the archive from Releases and unpack it. Then, while the printer is not printing, from a Linux computer:

    HOST=192.168.1.50 tools/install.sh           # your printer's address
    HOST=192.168.1.50 tools/install.sh remove    # takes it off and gives the screen back to Creality

It adds `/usr/data/tabaqa-screen` and `/etc/init.d/S99tabaqa`. None of Creality's files is changed, and after three crashes in a row the original interface comes back by itself.

**From anywhere (optional).** Download the official `mipsle` build of Tailscale, then `HOST=… tools/tailscale.sh <its folder>` puts it on the printer itself. Only your own devices can reach it, but they reach everything on it, SSH included: change the well-known root password first.

### Build and test

    git clone --depth 1 --branch v9.6.1 https://github.com/lvgl/lvgl
    git clone --depth 1 --branch v1.7.18 https://github.com/DaveGamble/cJSON cjson
    python3 -m venv venv && venv/bin/pip install ziglang==0.17.1 pillow fonttools
    venv/bin/python tools/build.py pc      # for this computer, with sanitizers
    venv/bin/python tools/build.py ke      # out/tabaqa-screen, one static file for the printer
    tools/bundle.py                        # packs it for tools/install.sh and the app; test/setup.sh and test/moonraker.sh test the installer

`test/wifi.py` tries the Wi-Fi pages against a pretend wpa_supplicant. `test/actions.py` presses every button against a pretend printer and compares the exact G-code. They use `tools/fake_printer.py` of the Tabaqa Android app, looked for in `~/Projects/printer-app`: https://github.com/Saleh123990/tabaqa-android

## من صنعه / Credits

صنع هذا البرنامج صالح (Saleh123990) بالتعاون مع Claude، نموذج الذكاء الاصطناعي من شركة Anthropic. الفكرة والقرارات والتجربة لصالح، والكود كُتب بمساعدة Claude. المشروع مستقل، وليس منتجا من Anthropic ولا معتمدا منها.

Made by Saleh (Saleh123990) together with Claude, Anthropic's AI model. The idea, the decisions and the testing are Saleh's; the code was written with Claude's help. This is an independent project, not a product of Anthropic and not endorsed by it.

## الرخصة / Licence

GPL-3.0-or-later. Contains LVGL and cJSON (MIT), musl (MIT), the Alexandria font and Font Awesome Free icons (SIL OFL): see `THIRD-PARTY.txt`. No code or artwork comes from other printer interfaces.

**Moonraker** is not part of this project. `boot/moonraker.sh` makes the printer download [Moonraker](https://github.com/Arksine/moonraker) (GPL-3.0, by Eric Callahan) as packed for these printers by [Creality Helper Script](https://github.com/Guilouz/Creality-Helper-Script) (GPL-3.0, by Guilouz), one fixed version, only when there is none. It goes where Helper Script puts it, so that tool can update or remove it. Thanks to both.

مشروع مستقل، غير تابع لشركة Creality ولا لمشروعي Klipper وMoonraker. الاستخدام على مسؤوليتك.
An independent project, not affiliated with or endorsed by Creality, Klipper or Moonraker. Their names only say what it works with. Use it at your own risk.
