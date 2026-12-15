# API مرجع Infinit Lab

نسخهٔ فعلی: **1.0.0**

هستهٔ بومی یک C ABI کوچک و یک قرارداد JSON دارد. UI، تست‌ها و ابزارهای بیرونی همگی از همین مسیر استفاده می‌کنند.

---

## ۱. C ABI

```c
#include "odecore.h"

char*       ode_solve(const char* request_json);
void        ode_free(char* text);
const char* ode_core_version(void);
```

| تابع | توضیح |
|---|---|
| `ode_solve` | درخواست JSON را می‌گیرد و یک رشتهٔ JSON تازه (`malloc`) برمی‌گرداند. در خطا هم JSON برمی‌گردد (`ok=false`). |
| `ode_free` | حافظهٔ رشتهٔ برگشتی را آزاد می‌کند. |
| `ode_core_version` | رشتهٔ ثابت نسخه، مثلاً `"1.0.0"`. |

ماشین‌حساب عمومی یک ABI جدا دارد و از طریق `libodecore` هم در دسترس است:

```c
#include "calc_kernel/c_api.h"

const char* calc_kernel_eval_json(const char* request_json);
void        calc_kernel_free_string(const char* text);
const char* calc_kernel_version(void);
```

قواعد:

- ورودی و خروجی UTF-8 هستند.
- `ode_solve` هرگز `NULL` برنمی‌گرداند مگر کمبود حافظه.
- فراخوانی‌ها مستقل‌اند؛ وضعیت سراسری تغییر نمی‌کند.

---

## ۲. حالت‌های درخواست

### ۲.۰. ماشین‌حساب عمومی (Architecture 2)

ورودی آزاد برنامه (معادله، عبارت، انتگرال، حد، مجموع، ماتریس و تجزیه)
از حالت `general` عبور می‌کند. این حالت روی هستهٔ `calc_kernel` سوار است؛
هسته خودش تشخیص می‌دهد چه کاری لازم است و سیاست «دقیق یا بدون فرم بسته»
را اعمال می‌کند.

```json
{
  "mode": "general",
  "input": "integral(x^2, x, 0, 1)",
  "x": "x",
  "lang": "fa"
}
```

- پاسخ همیشه دقیق است یا `closed_form=false` همراه با
  `error_code="no_closed_form"` برمی‌گرداند؛ هیچ تقریب عددی بی‌صدا
  جایگزین نمی‌شود.
- `solution` می‌تواند مجموعه باشد (`sin(x)=0`، نامساوی‌ها)؛ در این حالت
  `solution.latex` نمایش دقیق مجموعه است.
- ماتریس‌ها با `type_id="matrix"` و شکل `[[a,b],[c,d]]` برمی‌گردند.

### ۲.۱. حل معادله

```json
{
  "mode": "ode",
  "input": "y' = y",
  "x": "x",
  "y": "y",
  "particular": "",
  "lang": "en"
}
```

| فیلد | نوع | پیش‌فرض | توضیح |
|---|---|---|---|
| `mode` | string | `"ode"` | نوع عملیات |
| `input` | string | — | معادله |
| `x` | string | `"x"` | متغیر مستقل |
| `y` | string | `"y"` | متغیر وابسته |
| `particular` | string | `""` | جواب خصوصی اختیاری برای ریکاتی |
| `lang` | string | `"en"` | زبان متن خام گام‌ها/خطاها: `fa` فارسی، هر مقدار دیگر انگلیسی. رابط کاربری برای ده زبان دیگر از کلیدهای `title_key`/`note_key` استفاده می‌کند و به این متن خام وابسته نیست. |

### ۲.۲. رونسکی

```json
{
  "mode": "wronskian",
  "functions": ["sin(x)", "cos(x)"],
  "x": "x"
}
```

`functions` می‌تواند آرایهٔ رشته باشد (حداکثر ۶ تابع). رشتهٔ تکی هم پذیرفته می‌شود.

### ۲.۳. پوش خانواده

```json
{
  "mode": "envelope",
  "input": "y = c*x + c^2",
  "c": "c",
  "orthogonal": false,
  "x": "x",
  "y": "y"
}
```

برای مسیرهای قائم (متعامد)، `mode` را `"orthogonal"` بگذارید یا `orthogonal: true` بفرستید.

### ۲.۳.۱. مسیرهای مایل

```json
{
  "mode": "oblique",
  "input": "y = c*x",
  "c": "c",
  "angle": 45,
  "x": "x",
  "y": "y",
  "lang": "fa"
}
```

`angle` زاویهٔ ثابت تقاطع بر حسب درجه است و باید بین ۰ و ۹۰ باشد. رابطهٔ شیب‌ها:

`tan α = (m_t − m)/(1 + m_t m)` و بنابراین `m_t = (m + tan α)/(1 − m tan α)`.

زاویهٔ ۹۰ درجه به حالت قائم (`y′ = −1/y′`) تقلیل می‌یابد. خروجی این حالت در فیلدهای `trajectory`، `trajectory_explicit`، `trajectory_slope`، `trajectory_angle` و `trajectory_mode` برمی‌گردد.

### ۲.۴. انتگرال نامعین

```json
{
  "mode": "integral",
  "input": "2*x*cos(x^2)",
  "x": "x",
  "lang": "en"
}
```

روش انتگرال‌گیری به‌صورت خودکار انتخاب می‌شود و در فیلد `method` برمی‌گردد: `table`، `substitution`، `parts`، `rational`، `trig`، `expand`، `sum` یا `constant`. اگر پادمشتق مقدماتی پیدا نشود، `solution` شامل گرهٔ `Integral(...)` و `closed_form=false` است.

پاسخ شامل `checks` است: مشتق جواب با انتگرال‌ده مقایسه می‌شود.

### ۲.۵. مشتق

```json
{
  "mode": "derivative",
  "input": "x^3*sin(x)",
  "x": "x",
  "order": 1
}
```

`order` پیش‌فرض `1` است؛ رابط کاربری مرتبهٔ اول و دوم را ارائه می‌دهد. `type_id` مقدار `"derivative"` دارد. نام قابل‌نمایش نوع را رابط کاربری از `type_id` و کاتالوگ زبان خودش می‌سازد؛ `type_fa`/`type_en` برای سازگاری نگه داشته شده‌اند و ممکن است تهی باشند.

---

### ۲.۶. تحلیل رفتار تابع

```json
{"mode":"behaviour","input":"x^3 - 3*x","x":"x","xmin":-3,"xmax":3}
```

مشتق اول و دوم، نقطه‌های بحرانی، نقطه‌های عطف و بازه‌های یکنوایی را برمی‌گرداند. پاسخ شامل
`derivative`، `second_derivative`، `critical`، `inflections` و `pieces` است.

### ۲.۷. مماس و خط عمود

```json
{"mode":"tangent","input":"x^2","x":"x","at":"1"}
```

`tangent`، `normal`، `tangent_slope` و `normal_slope` را می‌دهد. اگر مماس افقی باشد،
`normal_slope` تهی است و خط عمود قائم است.

### ۲.۸. بهینه‌سازی روی بازهٔ بسته

```json
{"mode":"optimize","input":"x^3 - 3*x","x":"x","xmin":-2,"xmax":2}
```

همهٔ کاندیدها (نقطه‌های سکون و دو سر بازه) در `candidates` می‌آیند و `maximum`، `minimum`،
`maximum_at` و `minimum_at` نتیجهٔ مقایسه‌اند.

### ۲.۹. نرخ‌های مرتبط

```json
{"mode":"related_rates","input":"x^2 + y^2 = 25","var":"x","rate_var":"y","t":"t","q_value":3,"w_value":4,"given_rate":2}
```

رابطه نسبت به زمان مشتق می‌شود و نرخ خواسته‌شده جدا می‌شود. اگر `q_value`، `w_value` و
`given_rate` داده شوند، پاسخ عددی هم در `numeric_value` می‌آید؛ در غیر این صورت نمادین می‌ماند.

### ۲.۱۰. قضیهٔ مقدار میانگین و رول

```json
{"mode":"mvt","input":"x^2","x":"x","a":0,"b":2}
```

فرض‌های پیوستگی و مشتق‌پذیری در `checks` بررسی می‌شوند، شیب قاطع در `slope` و نقطه‌های
تضمین‌شده در `points` با مقدارشان در `point_values` برمی‌گردند. اگر `f(a) = f(b)` باشد،
`rolle_applies` درست است.

### ۲.۱۱. قضیهٔ کوشی

```json
{"mode":"cauchy","input":"x^2","g":"x^3","x":"x","a":0,"b":1}
```

نسبت `f′(c)/g′(c)` با نسبت تغییرات مقایسه می‌شود؛ `g(a) = g(b)` به‌عنوان نقض فرض گزارش می‌شود.

### ۲.۱۲. قاعدهٔ هوپیتال

```json
{"mode":"lhopital","input":"sin(x)","g":"x","x":"x","point":"0"}
```

مبهم بودن کسر بررسی می‌شود و حد در `solution` یا به‌صورت واگرایی گزارش می‌شود.

### ۲.۱۳. میدان جهت و نمودار

```json
{"mode":"field","input":"(x+y)dx + (x+2y)dy = 0","x":"x","y":"y","xmin":-6,"xmax":6,"ymin":-6,"ymax":6,"cols":17,"rows":17,"curves":6}
```

شیب در هر نقطه از `y′ = −M/N` (برای فرم دیفرانسیلی) یا از خود `y′` گرفته می‌شود. برای
معادله‌های درجهٔ دوم در `y′` (کلرو و لاگرانژ) هر دو شاخه عددی نگه داشته می‌شوند و مسیر از
شاخهٔ نزدیک‌تر پیروی می‌کند.

این حالت پاکت جواب ندارد و پاسخش فقط شبکهٔ نمونه‌برداری‌شده است:

| فیلد | نوع | معنی |
|---|---|---|
| `rhs` / `rhs_latex` | string | سمت راست `y′ = f(x, y)` به شکل خوانا و LaTeX |
| `xmin` / `xmax` / `ymin` / `ymax` | number | بازهٔ نمونه‌برداری |
| `cols` / `rows` | int | اندازهٔ واقعی شبکه؛ مقدار درخواست بین ۴ و ۶۱ محدود می‌شود و پاسخ اندازهٔ نهایی را برمی‌گرداند |
| `slopes` | (number\|null)[][] | ماتریس `rows × cols`؛ خانه‌ای که شیب در آن تعریف نشده `null` است |
| `curves` | object[] | هر منحنی با `ic_x`، `ic_y`، `xs` و `ys` (هم‌طول) |

در خطا، پاسخ همان پاکت خطای بخش ۴ است.

### ۲.۱۴. قالب‌بندی متن به LaTeX

```json
{"mode":"format","input":"2+3","lang":"en"}
```

متن پروژه‌ای را بدون پارس، ساده‌سازی یا حل به LaTeX نمایشی تبدیل می‌کند. برخلاف
`mode:"parse"` که شکل کانونی را برمی‌گرداند (`2+3` به `5` تبدیل می‌شود)، این حالت
همان چیزی را نگه می‌دارد که کاربر نوشته است؛ دفترچهٔ دست‌نویس از همین خروجی برای
برچسب‌زدن نمونهٔ ویرایش‌شده استفاده می‌کند.

| فیلد | نوع | معنی |
|---|---|---|
| `latex` | string | نمایش LaTeX متن ورودی؛ در حالت‌های دیگر تهی است |
| `error_code` | string | در ورودی خالی یا تبدیل‌نشدنی `invalid_expression` |

---

## ۳. پاسخ

نمونه (کوتاه‌شده):

```json
{
  "ok": true,
  "mode": "ode",
  "type_id": "separable",
  "type_fa": "",
  "type_en": "",
  "also_forms": ["separable", "linear"],
  "method": "separable",
  "variable": "x",
  "order": 1,
  "engine": "native",
  "error": "",
  "error_code": "",
  "closed_form": true,
  "time_ms": 0,
  "normalized": {"plain": "y", "pretty": "y", "latex": "y"},
  "solution": {"plain": "ln(abs(y)) - x", "pretty": "ln(|y|) − x", "latex": "\\ln\\left(\\left|y\\right|\\right) - x"},
  "is_explicit": true,
  "explicit_y": {"plain": "C*exp(x)", "pretty": "C·exp(x)", "latex": "C\\cdot e^{x}"},
  "param_x": null,
  "param_y": null,
  "param_name": "p",
  "singular": [],
  "wronskian": null,
  "independent": false,
  "envelope": [],
  "orthogonal": null,
  "orthogonal_explicit": false,
  "trajectory": null,
  "trajectory_explicit": false,
  "trajectory_slope": null,
  "trajectory_angle": 90,
  "trajectory_mode": "",
  "functions": [],
  "family": "",
  "steps": [
    {
      "title": "",
      "note": "",
      "title_key": "ode.t32",
      "note_key": "ode.n29",
      "params": {"n0": "1", "n1": "y"},
      "math": {"plain": "y", "pretty": "y", "latex": "y"}
    }
  ],
  "checks": [
    {"name": "", "ok": true, "detail": "", "name_key": "ode.c_exactness", "detail_key": "ode.c_exact_ok"}
  ],
  "warnings": [],
  "assumptions": []
}
```

### فیلدهای اصلی

| فیلد | نوع | معنی |
|---|---|---|
| `ok` | bool | تحلیل با موفقیت انجام شد |
| `mode` | string | `ode` / `wronskian` / `envelope` / `orthogonal` / `oblique` / `integral` / `derivative` / `behaviour` / `tangent` / `optimize` / `related_rates` / `mvt` / `cauchy` / `lhopital` / `topic` / `field` |
| `type_id` | string | شناسهٔ انگلیسی نوع؛ رابط کاربری نام نمایشی را از همین شناسه می‌سازد |
| `type_fa` / `type_en` | string | **منسوخ**: برای سازگاری نگه داشته شده و در عمل تهی است؛ به آن تکیه نکنید |
| `also_forms` | string[] | همهٔ خانواده‌های مرتبهٔ اول که معادله در آن‌ها جا می‌گیرد، به ترتیب کاتالوگ و با احتساب نوع اصلی |
| `method` | string | روش تشخیص‌داده‌شده (یا برای انتگرال، روش انتگرال‌گیری) |
| `error_code` | string | در پاسخ موفق تهی؛ در خطا شناسهٔ پایدار مثل `ode.f13` (بخش ۴) |
| `variable` | string | متغیر مستقل |
| `order` | int | مرتبهٔ معادله یا مشتق |
| `closed_form` | bool | جواب شامل انتگرال غیرمقدماتی نیست |
| `solution` | ExView? | جواب ضمنی یا صریح |
| `explicit_y` | ExView? | جواب صریح `y(x)` در صورت وجود |
| `is_explicit` | bool | `explicit_y` معتبر است |
| `param_x` / `param_y` | ExView? | جواب پارامتری (لاگرانژ) |
| `singular` | ExView[] | جواب‌های منفرد |
| `wronskian` | ExView? | دترمینان رونسکی |
| `independent` | bool | استقلال خطی |
| `envelope` | ExView[] | منحنی‌های پوش |
| `orthogonal` | ExView? | جواب مسیرهای قائم (حالت ۹۰ درجه) |
| `orthogonal_explicit` | bool | جواب قائم صریح است |
| `trajectory` | ExView? | جواب مسیرهای مایل یا قائم |
| `trajectory_explicit` | bool | جواب مسیرها صریح است |
| `trajectory_slope` | ExView? | سمت راست `y′ = f(x,y)` برای رسم میدان جهت |
| `trajectory_angle` | double | زاویهٔ تقاطع بر حسب درجه (۹۰ برای قائم) |
| `trajectory_mode` | string | `orthogonal` یا `oblique` |
| `steps` | Step[] | مسیر حل |
| `checks` | Check[] | گواهی‌های اعتبار |
| `warnings` | string[] | هشدارها (مثلاً «پوش ندارد») |
| `assumptions` | string[] | فرض‌های دامنه |

### `ExView`

هر عبارت سه نمایش دارد:

| کلید | کاربرد |
|---|---|
| `plain` | ASCII، مناسب پارس مجدد و تست |
| `pretty` | یونیکد با کسرها، توان‌های بالانویس، `∫`، `√` |
| `latex` | کد LaTeX برای کپی/گزارش |

اگر عبارت وجود نداشته باشد، مقدار `null` است.

### `Step`

```json
{
  "title": "",
  "note": "",
  "title_key": "ode.t32",
  "note_key": "ode.n29",
  "params": {"n0": "1", "n1": "y"},
  "math": {"plain": "y", "pretty": "y", "latex": "y"}
}
```

`title`/`note` متن خام زبان درخواست‌اند و در پاسخ‌های جدید تهی‌اند؛ رابط کاربری `title_key`/`note_key` را در کاتالوگ خودش ترجمه می‌کند و `params` را جای‌گذار می‌کند. `math` می‌تواند `null` باشد (گام توضیحی).

### `Check`

```json
{"name": "", "ok": true, "detail": "", "name_key": "ode.c_exactness", "detail_key": "ode.c_exact_ok"}
```

مانند `Step`، متن خام تهی است؛ `name_key`/`detail_key` برای ترجمه و `detail_math` (اختیاری) برای عددهای جای‌گذاری‌شده است.

---

## ۴. خطاها

پاسخ خطا همان پاکت پاسخ است، با `ok=false`، `error_code` پایدار و متن خام اختیاری:

```json
{
  "ok": false,
  "mode": "ode",
  "error": "",
  "error_code": "ode.f13",
  "error_params": {},
  "error_detail": "",
  "error_point": null,
  "steps": [],
  "checks": [],
  "warnings": [],
  "assumptions": []
}
```

| فیلد | معنی |
|---|---|
| `error_code` | شناسهٔ پایدار؛ رابط کاربری کلید `error.<code>` را ترجمه می‌کند |
| `error_params` | جای‌گذارهای متن خطا (مثلاً `{"p0": "x"}`) |
| `error_detail` | جزئیات فنی برای گزارش خطا، نه برای نمایش |
| `error_point` | موقعیت کاراکتر در ورودی، اگر پارسر بداند |
| `error` | متن خام زبان درخواست؛ در پاسخ‌های جدید تهی است |

کدهای رایج:

| کد | معنی |
|---|---|
| `invalid_expression` | عبارت خوانده نشد یا خالی است |
| `bad_request` | JSON یا فیلد اجباری ناقص است |
| `bad_latex` | `mode:"latex"` نتوانست LaTeX را تبدیل کند |
| `ode.f13` | معادله هیچ مشتق یا دیفرانسیل صریحی ندارد |
| `ode.f9` | جملهٔ ناهمگن پوشش داده نشده است |
| `ode.f14` | معادلهٔ مرتبهٔ بالا در قالب پشتیبانی‌شده نیست |
| `ode.f17` | ضرایب عددی از حد مجاز بزرگ‌تر شدند |

فهرست کامل کدها در `app/assets/i18n/en.json` زیر کلیدهای `error.*` است؛ ۱۵۵ کد وجود دارد و هر کد باید در هر دو زبان `en` و `fa` ترجمه داشته باشد.

## ۵. نمونه‌های `curl`-like (بدون سرور)

هسته سرور ندارد؛ از Python `ctypes`:

```python
import ctypes, json

lib = ctypes.CDLL("core/build/lib/libodecore.so")
lib.ode_solve.argtypes = [ctypes.c_char_p]
lib.ode_solve.restype = ctypes.c_void_p
lib.ode_free.argtypes = [ctypes.c_void_p]

ptr = lib.ode_solve(json.dumps({"mode": "ode", "input": "y'' + y = 0"}).encode())
try:
    print(ctypes.string_at(ptr).decode())
finally:
    lib.ode_free(ptr)
```

از Dart:

```dart
final engine = NativeEngine.instance;
final result = engine.solveOde("y' = y");
print(result.primary?.pretty);
```

---

## ۶. نسخه‌پذیری

- افزودن فیلد جدید به پاسخ، سازگار است (کلاینت‌ها باید فیلد ناشناخته را نادیده بگیرند).
- تغییر معنی فیلد موجود یا حذف آن، نسخهٔ major را افزایش می‌دهد.
- `ode_core_version()` و فیلد `engine` برای گزارش خطا مفیدند.

---

## ۷. نکات امنیتی

- پارسر JSON محدود و بازگشتی است؛ عمق ورودی توسط UI کنترل می‌شود.
- پارسر ریاضی سقف عمق (۲۰۰) دارد.
- هیچ کد ورودی اجرا نمی‌شود؛ فقط AST ساخته می‌شود.
- `ode_solve` رشتهٔ ورودی را تغییر نمی‌دهد.

---

## ۸. کارگاه‌های موضوعی (`mode: "topic"`)

کارگاه‌های درسی با `{"mode": "topic", "topic": "<id>", ...}` فراخوانی می‌شوند.
پارامترهای عددی در کلیدهای هم‌نام و پارامترهای متنی در همان سطح JSON فرستاده
می‌شوند؛ کلیدی که فرستاده نشود، پیش‌فرض کارگاه را به کار می‌برد.

پارامترهای فهرستی (`data`، `points`، `edges`، `table`، `matrix` و مانند آن) با
رشتهٔ تهی معنی «دادهٔ نمونه» ندارند: رشتهٔ تهی صریح، ورودی نامعتبر است و پاسخ
کددار (`bad_arguments` یا `geom_bad_data`) برمی‌گرداند. رابط Flutter فیلدهای
تهی را اصلاً نمی‌فرستد، پس این تفاوت فقط برای فراخوان‌های مستقیم API دیده
می‌شود.

کارگاه `geom_bezier_spline` افزون بر بزیه، B-spline و NURBS را هم می‌پذیرد:
اگر یکی از کلیدهای `degree`، `knots` یا `weights` فرستاده شود، شاخهٔ عمومی فعال
می‌شود. `degree` عدد صحیح ۱ تا ۱۰ است، `knots` باید `n + p + 2` گرهٔ غیرنزولی
با تکراری‌بودن حداکثر `p + 1` باشد (در صورت نبود، گره‌های گیره‌ای یکنواخت ساخته
می‌شوند)، `weights` یک وزن مثبت برای هر نقطهٔ کنترل است و `t` باید در بازهٔ
`[U_p, U_{n+1}]` باشد. `insert` یک گره را با الگوریتم بوم درج می‌کند. پاسخ شامل
`basis`، `basis_grid`/`basis_i` (برای نمودار توابع پایه)، `segment_control` و
`elevated_control` است و چک‌های `check.geom_bspline_*` اتحادهای آن را دقیق
می‌آزمایند. نبود این کلیدها خروجی بزیه را بدون تغییر نگه می‌دارد.

کارگاه `discrete_recurrence` ریشه‌های مختلط را برای هر مرتبه پشتیبانی می‌کند:
پس از حذف ریشه‌های گویا، چندجمله‌ای مشخصه به عوامل درجهٔ دومِ دقیق تجزیه
می‌شود و هر عامل با ممیز منفی زوج مزدوج $r e^{\pm i\theta}$ می‌دهد. جمله‌های
$r^n\cos n\theta$ و $r^n\sin n\theta$ (با ضریب $n^t$ برای عامل تکراری) ساخته
می‌شوند؛ ریشه‌ها، شعاع و زاویه دقیق‌اند و تنها ثابت‌ها از مقادیر اولیه به‌صورت
عددی بازیابی می‌شوند. جملهٔ درخواستی همچنان عدد گویای دقیق است و
`check.values_are_consistent` برای ایندکس‌های بزرگ، فرم بسته را روی جمله‌های
اول می‌آزماید. چندجمله‌ای بدون عامل گویا یا درجهٔ دوم (مثلاً مکعبی تجزیه‌ناپذیر)
همچنان بدون فرم بسته می‌ماند و فقط جملهٔ دقیق را برمی‌گرداند.

کارگاه `discrete_recurrence` یک پارامتر `task` هم می‌پذیرد. مقدار پیش‌فرض
`linear` همان بازگشتی خطی با ضرایب ثابت است. `task=master` قضیهٔ اصلی را برای
$T(n)=aT(n/b)+n^p\log^k n$ و `task=akra` معادلهٔ آکرا–بازی را برای
$T(n)=\sum_i a_iT(b_in)+n^p\log^k n$ حل می‌کند. در حالت master، `a` و `b` صحیح
و به‌ترتیب $\ge 1$ و $\ge 2$ هستند؛ در حالت akra، `a` و `b` فهرست‌های گویا با
طول یکسان‌اند و هر $b_i$ در بازهٔ $(0,1)$ است. `p` گویا و `log_power` صحیح
نامنفی (حداکثر ۶) است.

پاسخ یک کلاس $\Theta$ است، نه یک جملهٔ منفرد. مقایسهٔ `p` با نقطهٔ آبخیز
($\log_ba$ یا $p^*$) یکی از سه حالت را انتخاب می‌کند: `p` کوچک‌تر رشد
$n^{\text{آبخیز}}$، برابری رشد $n^p\log^{k+1}n$ و `p` بزرگ‌تر رشد
$n^p\log^kn$ می‌دهد. `check.recurrence_master_exponent` (یا
`check.recurrence_akra_exponent`) اتحاد نقطهٔ آبخیز را می‌آزماید،
`check.recurrence_master_regularity` شرط $a/b^p<1$ را در حالت ۳، و
`check.recurrence_*_growth` نمونه‌های $T(b^m)$ یا $T(n)$ را بر مرتبهٔ
پیش‌بینی‌شده تقسیم می‌کند و پایداری نسبت را می‌خواهد. اگر ضریب کوچک‌سازی به ۱
نزدیک باشد و نمونه‌گیری به عمق کافی نرسد، کلاس رشد همچنان برگردانده می‌شود و
`warning.recurrence_akra_numeric_skipped` گزارش می‌شود. `a` غیرصحیح یا غیرمثبت،
`b<2` در master، فهرست‌های ناهم‌طول یا تهی، $b_i$ بدون کوچک‌سازی، `p` بیرون از
$[-100,100]$، `log_power` منفی یا بزرگ و `task` ناشناس `bad_arguments`
می‌دهند؛ شمارش‌های بزرگ `number_too_large`.

کارگاه `discrete_gcd` بزرگ‌ترین مقسوم‌علیه مشترک دو عدد صحیح `a` و `b` را
می‌دهد و زنجیرهٔ تقسیم اقلیدس را سطر‌به‌سطر چاپ می‌کند؛ باقی‌ماندهٔ آخرِ ناصفر
خودِ جواب است و `check.discrete_gcd_divides` بخش‌پذیری هر دو ورودی را می‌آزماید.
ضرایب بزو از الگوریتم اقلیدس تعمیم‌یافته می‌آیند و در ۱۲۸ بیت بازبینی می‌شوند،
پس `a` و `b` تا بازهٔ کامل ۶۴-بیتی دقیق می‌مانند. ک.م.م از
$\operatorname{lcm}(a,b)=|ab|/\gcd(a,b)$ حساب می‌شود؛ اگر از بازهٔ ۶۴-بیتی
بزرگ‌تر شود، به‌جای سرریز خاموش `warning.discrete_gcd_lcm_overflow` گزارش
می‌شود. فیلد اختیاری `c` معادلهٔ دیوفانتی $ax+by=c$ را می‌آورد: اگر
$\gcd(a,b)\nmid c$ باشد گام «بدون جواب» با
`warning.discrete_gcd_no_solution` می‌آید، وگرنه یک جواب خاص و خانوادهٔ کامل
$x=x_0+(b/g)t$، $y=y_0-(a/g)t$ چاپ و با `check.discrete_gcd_diophantine`
آزموده می‌شود. ورودی غیرصحیح، `gcd(0,0)` و سرریز ضرایب کد
`bad_arguments` یا `integer_overflow` می‌گیرند. مرجع: Shoup،
*Computational Number Theory*، §4.1–4.2.

کارگاه `discrete_genfunc` توابع مولد را در سه حالت می‌آورد. با
`task=recurrence` ضرایب بازگشتی `coeffs` و مقادیر اولیهٔ `initials` گرفته
می‌شود، مخرج $Q(x)=1-c_1x-\dots-c_kx^k$ و صورت $P(x)$ از همان مقادیر ساخته
می‌شود و ضریب $[x^n]$ با توان‌رسانی دقیق به پیمانهٔ چندجمله‌ای مشخصه می‌آید.
با `task=rational` مستقیم $P(x)/Q(x)$ از فیلدهای `num` و `den` خوانده
می‌شود؛ $Q(0)$ غیرصفر و $\deg P<\deg Q$ لازم است و دنباله با تقسیم سری
توانی بازسازی می‌شود. در هر دو حالت اگر مخرج به عوامل خطی گویا تجزیه شود،
گام کسرهای جزئی با ضرایب دقیق (دستگاه خطی $k\times k$) چاپ می‌شود و فرم بسته
از `solveLinearRecurrence` می‌آید؛ برای یک عامل درجه‌دوم تحویل‌ناپذیر گام
کسرهای جزئی حذف می‌شود و اگر فرم بسته ممکن نباشد
`warning.discrete_genfunc_no_closed_form` می‌آید. `task=convolution` دنباله‌های
`seq` و `seq2` را با `kind=ogf` (کانولوشن معمولی) یا `kind=egf` (کانولوشن
دوجمله‌ای) می‌آمیزد و هر ضریب را با جمع مستقیم روی شکاف‌ها می‌آزماید. شاخص
`index` منفی یا بزرگ‌تر از یک میلیون، ورودی غیرگویا و تابع گویای ناسره کد
`bad_arguments` یا `number_too_large` می‌گیرند. مرجع: Wilf،
*generatingfunctionology*، §1.2 و §2.2–2.3؛ برای توابع مولد نمایی
Flajolet–Sedgewick، *Analytic Combinatorics*، فصل II.

کارگاه `discrete_group` گروه‌های متناهی را دقیق می‌آورد. با `task=cayley`
جدول کِیلی یکی از خانواده‌های `zn` (جمعی، ۲ تا ۱۲)، `znstar` (یکه‌های Z_n، تا
۱۶ عنصر)، `sn` (درجهٔ ۱ تا ۴) یا `dn` (۲n تقارن، n تا ۶) ساخته می‌شود؛ هر
سطر حاصل‌ضرب $a_i a_j$ است و مرتبهٔ هر عنصر، آبلی‌بودن و دوری‌بودن همراه با
مولد چاپ می‌شود. با `task=permutation` نماد چرخه‌ای `perm` (و اختیاری `perm2`)
در S_n خوانده می‌شود: تجزیهٔ چرخه‌ای، نقاط ثابت، مرتبه (ک.م.م طول چرخه‌ها)،
علامت (زوج/فرد)، حاصل‌ضرب از راست به چپ و وارون. `task=subgroup` زیرگروه
تولیدشده با `gens` (برچسب‌ها یا شمارهٔ از ۱) را می‌سازد، هم‌مجموعه‌های چپ را
با نماینده فهرست می‌کند، نرمال‌بودن را می‌گوید و قضیهٔ لاگرانژ
$|G|=|H|\cdot[G:H]$ را می‌آزماید. `task=verify` جدولی با درایه‌های ۰ تا
$m-1$ و $m\le 8$ را می‌گیرد و نخستین اصلِ نقض‌شده — بستار، شرکت‌پذیری، همانی
یا وارون — را با شاهد عینی گزارش می‌کند؛ اگر جدول گروه باشد، پنج بررسی
`check.discrete_group_*` را می‌گذراند. همهٔ محاسبات صحیح‌اند و هیچ گامی به
ممیز شناور نمی‌افتد. خانوادهٔ بیرون سقف، درایهٔ بیرون بازه یا ورودی ناخوانا
`bad_arguments` می‌گیرد. مرجع: Dummit–Foote، *Abstract Algebra*،
§1.1–1.4 و §3.1–3.2؛ Jacobson، *Basic Algebra I*، §1.3–1.4.

کارگاه `discrete_graph_paths` با `task=order` پیمایش عمق‌اول را کامل می‌کند:
از ریشهٔ `source` (و سپس رأس‌های دیگر به ترتیب صعودی) یک جنگل DFS می‌سازد،
زمان کشف و پایان هر رأس را در بازهٔ $1..2n$ می‌دهد، هر یال را با قاعدهٔ
رنگ‌ها به درختی/بازگشتی/پیش‌رو/متقاطع دسته می‌کند، ترتیب توپولوژیکی را
به‌صورت معکوس ترتیب پایان می‌دهد و مؤلفه‌های قویاً همبند را با تارجان
می‌آورد. اگر یال بازگشتی وجود داشته باشد، دور جهت‌دار از زنجیرهٔ والدها
چاپ و `warning.discrete_graph_cycle` گزارش می‌شود؛ چهار بازبینی مستقل
(زمان‌ها، دسته‌ها، ترتیب، افراز مؤلفه‌ها) نتیجه را می‌سنجند. مرجع: Cormen و
همکاران، *Introduction to Algorithms*، فصل ۲۰ (DFS، ترتیب توپولوژیکی و
مؤلفه‌های قویاً همبند).

در `task=mst` جدول `kruskalRounds` هر یال مرتب‌شده را با تصمیم «add» یا
«skip» و وزن جمع‌شدهٔ درخت تا آن لحظه نشان می‌دهد؛ یال دقیقاً وقتی پذیرفته
می‌شود که دو سرش هنوز در دو مؤلفهٔ متفاوت باشند، و بازبینی
`check.discrete_kruskal_rounds` هر تصمیم و جمع‌ها را با پیمایش دوبارهٔ
مجموعه‌های جدا از هم می‌سنجد. `method=prim` همان درخت را از رأس صفر رشد
می‌دهد و ترتیب افزودن یال‌ها را چاپ می‌کند؛ هر دو روش باید به وزن یکسان
برسند (`check.discrete_mst_matches_kruskal`). مسیر کوتاه پیش‌فرض دیجکسترا
است و `task=shortest` پس از هر قطعی‌شدن یک رأس، کل آرایهٔ فاصله‌ها را در
گام `step.title.discrete_dijkstra_rounds` چاپ می‌کند؛
`check.discrete_dijkstra_rounds` تضمین می‌کند هر رأس یک بار قطعی شود،
فاصلهٔ قطعی‌شده دیگر تغییر نکند و سطرها فقط کاهش یابند. `task=bellman_ford`
دورهای آزادسازی و تشخیص دور منفی را می‌دهد و `task=floyd` ماتریس فاصلهٔ
همهٔ جفت‌ها را. مرجع: Cormen و همکاران، فصل‌های ۲۲–۲۴؛ Ahuja و همکاران،
*Network Flows* برای جریان و برش.

کارگاه `prob_joint` یک توزیع مشترک متناهی را از جدول احتمال می‌خواند. فیلد
`table` سطرهای $X$ و ستون‌های $Y$ را با احتمال‌های گویا می‌دهد و فیلدهای
اختیاری `x` و `y` برچسب مقادیر را تعیین می‌کنند (خالی یعنی $0,1,\dots$)؛ جدول
تا $12\times12$ خانه پذیرفته می‌شود، برچسب‌ها باید یکتا باشند و مجموع خانه‌ها
دقیقاً یک. با `task=summary` حاشیه‌ها، $E[X]$، $E[Y]$، واریانس‌ها،
$E[XY]$، کوواریانس و استقلال همهٔ دقیق‌اند؛ همبستگی چون ریشهٔ دوم دارد عددی
گزارش می‌شود و اگر یکی از واریانس‌ها صفر باشد حذف و
`warning.prob_joint_zero_variance` داده می‌شود. `task=conditional` توزیع
شرطی $P(Y=y\mid X=x)$ را برای `given` بازبهنجار می‌کند و میانگین و واریانس
شرطی را می‌آورد؛ شرط بر مقداری با احتمال صفر `not_evaluable` می‌گیرد.
`task=independence` جدول حاصل‌ضرب حاشیه‌ها را می‌سازد و نخستین خانهٔ ناسازگار
را با هر دو مقدار گزارش می‌کند. `task=lotus` عبارت `g` را روی شبکه ارزیابی
می‌کند: چندجمله‌ای در $x$ و $y$ دقیق است و جمع
$E[g(X,Y)]=\sum g(x,y)P(x,y)$ با گروه‌بندی برج (به‌ازای هر مقدار $Y$) دوباره
حساب و سنجیده می‌شود؛ برای تابع غیرچندجمله‌ای (مثل `sin(x)`) مقدار عددی با
`closedForm = false` برمی‌گردد و نماد ناشناخته یا تقسیم بر متغیر
`bad_arguments` می‌گیرد. مرجع: Ross، *A First Course in Probability*،
فصل ۶؛ Bertsekas–Tsitsiklis، *Introduction to Probability*، §۴.۲–۴.۳؛
Hogg–McKean–Craig، *Introduction to Mathematical Statistics*، §۲.۳.
