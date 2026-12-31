[الرئيسية](../README.md) / ٦

# دليل المصادر

لكل تجربة صور أو سجلات محفوظة محليًا. نُشرت الأرقام والبصمات والصور المختارة فقط. المسارات هنا أسماء نسبية للبحث في أرشيف المشروع، ولا تشير إلى ملفات خام في المستودع. البصمة تعرّف الملف عند توفره ولا تسمح بإعادة تكوينه.

| المرجع | مصدر المعلومة | نطاق الاستدلال |
|---|---|---|
| H1 | `Power-Glyph-UI-20261215.md`، `ui-analysis/boot.log`، `before-fcsel.log` | أوقات الإقلاع، استعادة القاعدة، أعطال FCSEL |
| S1 | `Persistent-v1/STORAGE-REVIEW.md` و`performance-review-20261219.md` | تركيب APFS، خطأ الكتابة، امتلاء المسار المؤقت وقياسات المعالج |
| G1 | `gpu-integration-handoff-20261222.md` و`preswitch.raw` | الفرق بين الرسم البرمجي ومسار GPU الخاص، واستجابة Settings |
| G2 | `ui-variant/20261226-ui3-findings.md` | ترتيب أعطال UI3 وUI4 وقراءات SMMU ثم تصحيح GMEM |
| M | `run_gmem/run-20261226-220851/before-n.raw` و`gmem.json` | [العدادات والبصمات](../evidence/R31M.json) |
| N | `run_icons/run-20261226-221852/live-12.raw` و`icons-r31n.json` و`watch-icons.log` | [آخر قراءة قبل انقطاع USB](../evidence/R31N.json) |
| M + N | `live-00.raw` إلى `live-11.raw` من مجلدي التشغيل السابقين | [مقارنة الفهارس المتطابقة](../evidence/paired.csv) |

## بصمات SHA-256 لعينات مرجعية

```text
H1 boot         b4408e55d094e379a282e4765dc1de93ca5e8f75c3389ad5e6d9c7ad6e9252dd
H1 before-fcsel c4f160d2d9484509e4870af4ee09f9425236df7d8acc1016493d5e35d4b60afb
S1 current      7ef3cdf1ad24267c5a4f198f32bb84ebb0c2e05fc97333ce96f459c7830a051d
G2 UI3          348735efe5bb589b36bb3b64b37d4d68d8379322b824005c62c3b5748a416b17
G2 UI4          0e0c24965e90b474fd4a01beaf7365862f0b6d56180aebaa841dfa2b7b69a739
G2 FaultAddr    0d8193d4b25ce961e361e3048ba0f439d6b6d39c38094d188993871e21825ea5
```

## الصور

| الملف | أصل اللقطة |
|---|---|
| [القفل](../assets/lock.png) | `r15memcpu/lock-013214.png` |
| [الرئيسية](../assets/home.png) | `r15memcpu/home-013907.png` |
| [الإعدادات](../assets/settings.png) | `r20ui/R19MC-settings.png` |
| [أيقونات التابلت](../assets/icons.png) | صورة المستخدم الخارجية في جلسة M قبل الانتقال إلى N |

تأكيد ظهور الواجهة، وصعوبة التمرير، والشاشة الرمادية، وعودة رمز الشحن هي ملاحظات مستخدم الجهاز. تقديرات التأخير بالثواني ليست عينات آلية. لا تحتوي الصور المرفقة على صور أقسام الجهاز أو ملفات حسابه.
