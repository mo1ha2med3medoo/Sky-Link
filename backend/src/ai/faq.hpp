#pragma once
// The offline answer: when no AI service can be reached, the question is matched against these frequently
// asked questions by keywords (English and Arabic). A keyword ending in "!" is a strong one (worth 2).
// An answer needs a score of at least 2. Pure code.
#include <optional>
#include <string>
#include <vector>

#include "ai/policy.hpp"
#include "algorithms/text.hpp"

namespace ai {

struct FaqEntry {
  std::string id;
  std::vector<std::string> keywords;
  std::string en, ar;
};

inline const std::vector<FaqEntry>& faqEntries() {
  static const std::vector<FaqEntry> entries = {
      {"greeting", {"hello!", "hi!", "hey!", "مرحبا!", "اهلا!", "السلام!", "هاي!"},
       "Hello! I'm SkyLink Assistant. I can help with booking an appointment, payment, cancelling or rescheduling, tracking a booking, documents, fees and finding the nearest appointment.",
       "أهلاً بك! أنا مساعد SkyLink. أقدر أساعدك في حجز موعد، والدفع، والإلغاء أو تغيير الموعد، ومتابعة الحجز، والمستندات، والرسوم، وأقرب موعد."},
      {"booking", {"book!", "reserve!", "how", "steps", "start", "appointment", "حجز!", "احجز!", "اسجل", "ازاي", "كيف", "خطوات", "موعد"},
       "To book: 1) search for your visa, 2) open it and press Book, 3) choose an appointment (or use Nearest appointment), 4) enter the applicant details, 5) review and confirm. You will get a QR confirmation, then pay to move the application forward.",
       "للحجز: 1) ابحث عن التأشيرة، 2) افتحها واضغط «احجز»، 3) اختر موعداً (أو استخدم «أقرب موعد»)، 4) أدخل بيانات المتقدم، 5) راجع وأكّد. هتحصل على تأكيد بكود QR، وبعدها تدفع عشان الطلب يكمل."},
      {"payment", {"pay!", "payment!", "paid", "card", "credit", "checkout", "دفع!", "ادفع!", "الدفع!", "بطاقه", "كارت", "فيزا"},
       "After booking, open the booking and press Pay now. Payment is simulated in this demo: use the test card 4242 4242 4242 4242 with any future date and any 3-digit code. No real money is charged. When it succeeds the status becomes Paid and you get a receipt.",
       "بعد الحجز افتح الحجز واضغط «ادفع الآن». الدفع محاكاة في هذه النسخة التجريبية: استخدم البطاقة 4242 4242 4242 4242 مع أي تاريخ مستقبلي وأي 3 أرقام. لا يتم خصم أي أموال حقيقية. بعد النجاح تصبح الحالة «تم الدفع» ويظهر إيصال."},
      {"cancel", {"cancel!", "cancellation!", "refund!", "الغاء!", "الغي!", "الغيه!", "استرداد!", "استرجاع!", "booking", "حجز"},
       "To cancel, open My bookings, choose the booking and press Cancel. You can cancel until the application reaches a final status (Approved, Rejected or Cancelled). Refunds are not real in this demo.",
       "للإلغاء افتح «حجوزاتي» واختر الحجز واضغط «إلغاء». ينفع الإلغاء قبل ما يصل الطلب لحالة نهائية (موافق عليه، مرفوض أو ملغي). الاسترداد غير حقيقي في هذه النسخة التجريبية."},
      {"reschedule", {"reschedule!", "postpone!", "change", "move", "appointment", "date", "تاجيل!", "تغيير", "اغير", "غير", "موعد", "ميعاد", "تعديل"},
       "To change your appointment, open My bookings, choose the booking and press Reschedule, then pick a new slot. It is possible while the status is still before the final steps.",
       "لتغيير الموعد افتح «حجوزاتي» واختر الحجز واضغط «تغيير الموعد» ثم اختر موعداً جديداً. ده متاح طول ما الحالة لسه قبل الخطوات النهائية."},
      {"tracking", {"track!", "tracking!", "status!", "where", "reference!", "code", "تتبع!", "متابعه!", "حاله!", "مرجع!", "كود", "رقم"},
       "Open the Tracking page and enter your booking reference (it looks like VB-XXXXXXXX), or open My bookings to see all your bookings with their status. You can also paste the reference here and I will check it.",
       "افتح صفحة «تتبع الحجز» وأدخل رقم المرجع (شكله VB-XXXXXXXX)، أو افتح «حجوزاتي» لترى كل حجوزاتك وحالتها. ينفع كمان تكتب رقم المرجع هنا وأنا أتحقق منه."},
      {"documents", {"document!", "documents!", "papers!", "required!", "passport", "photo", "مستندات!", "المستندات!", "اوراق!", "مطلوب!", "جواز", "صوره"},
       "Each visa page lists the required documents (mandatory ones are marked). Open the visa from Visa search to see exactly what you need.",
       "كل تأشيرة ليها صفحة بالمستندات المطلوبة (والإلزامي منها متعلّم). افتح التأشيرة من «البحث عن التأشيرات» وهتشوف المطلوب بالظبط."},
      {"fees", {"fee!", "fees!", "cost!", "price!", "much", "رسوم!", "الرسوم!", "سعر!", "تكلفه!", "كام", "بكام"},
       "Fees depend on the country and the visa type. Open Visa search, pick the country, and the fee is shown on each visa card and on the visa page.",
       "الرسوم بتختلف حسب الدولة ونوع التأشيرة. افتح «البحث عن التأشيرات» واختر الدولة وهتلاقي الرسوم على كل تأشيرة وفي صفحتها."},
      {"processing", {"processing!", "duration!", "long", "days", "time", "مده!", "المده!", "يستغرق!", "وقت", "يوم"},
       "The processing time in days is shown on each visa card and visa page. It depends on the country and the visa type.",
       "مدة المعالجة بالأيام ظاهرة على كل تأشيرة وفي صفحتها، وبتختلف حسب الدولة ونوع التأشيرة."},
      {"nearest", {"nearest!", "closest!", "near", "center!", "centre!", "location", "map", "اقرب!", "مركز!", "المراكز!", "قريب", "خريطه"},
       "Use Nearest appointment: choose the visa type and your city, and SkyLink finds the closest center with a free slot, using the road network between the centers (shortest path).",
       "استخدم «أقرب موعد»: اختر نوع التأشيرة ومدينتك، وSkyLink بيلاقي أقرب مركز فيه موعد متاح باستخدام شبكة الطرق بين المراكز (أقصر طريق)."},
      {"language", {"language!", "arabic!", "english!", "switch", "لغه!", "اللغه!", "عربي!", "انجليزي!", "عربى!"},
       "You can switch between Arabic and English from the language button in the top bar. The layout switches to right-to-left for Arabic.",
       "تقدر تبدّل بين العربية والإنجليزية من زر اللغة في الشريط العلوي. والصفحة بتتحول لليمين-لليسار مع العربية."},
      {"notifications", {"notification!", "notifications!", "reminder!", "reminders!", "bell", "email", "اشعار!", "اشعارات!", "الاشعارات!", "تذكير!", "جرس", "ايميل"},
       "You get a notification (the bell icon) and a simulated e-mail for every important step: booking created, payment, status changes. A reminder is sent about 24 hours before your appointment.",
       "بتوصلك إشعارات (أيقونة الجرس) وإيميل محاكى عند كل خطوة مهمة: إنشاء الحجز والدفع وتغيير الحالة. وبيوصلك تذكير قبل الموعد بحوالي 24 ساعة."},
      {"account", {"account!", "register!", "signup", "login!", "password!", "sign", "حساب!", "تسجيل!", "دخول!", "كلمه", "سر"},
       "Create an account from Register (a valid e-mail and a password with at least 8 characters including a letter and a digit), then sign in. You need an account to book, pay and see your bookings.",
       "أنشئ حساباً من «إنشاء حساب» (إيميل صحيح وكلمة مرور 8 أحرف على الأقل فيها حرف ورقم) ثم سجّل الدخول. محتاج حساب عشان تحجز وتدفع وتشوف حجوزاتك."},
      {"simulated", {"real!", "fake!", "demo!", "prototype!", "simulated!", "embassy!", "money", "حقيقي!", "تجريبي!", "محاكاه!", "سفاره!", "فلوس"},
       "SkyLink is a university demo. Payments, e-mails and any connection to embassies are simulated: no real money is charged and no real visa is issued.",
       "SkyLink مشروع جامعي تجريبي. الدفع والإيميلات وأي ربط مع السفارات كلها محاكاة: لا يتم خصم أموال حقيقية ولا إصدار تأشيرة حقيقية."},
      {"status", {"mean", "meaning", "means", "paid", "approved!", "rejected!", "review!", "pending!", "معني", "يعني", "معناها", "موافقه!", "رفض!", "مراجعه!"},
       "Statuses in order: Payment pending, Paid, Documents under review, Additional documents required (only if needed), Appointment confirmed, then Approved or Rejected. Cancelled is also possible before the end.",
       "الحالات بالترتيب: في انتظار الدفع، تم الدفع، المستندات قيد المراجعة، مطلوب مستندات إضافية (لو لزم)، تم تأكيد الموعد، ثم موافق عليه أو مرفوض. والإلغاء ممكن قبل النهاية."},
      {"privacy", {"privacy!", "safe!", "secure!", "data!", "personal", "خصوصيه!", "بيانات!", "امان", "امن", "ءامن"},
       "Please do not type passport numbers, card numbers, phone numbers or passwords in the chat. SkyLink removes personal details from your messages before they reach any AI service.",
       "من فضلك لا تكتب أرقام الجواز أو البطاقات أو الهاتف أو كلمات المرور في الشات. SkyLink بيشيل البيانات الشخصية من رسائلك قبل ما توصل لأي خدمة ذكاء اصطناعي."},
      {"qr", {"qr!", "confirmation!", "print!", "طباعه!", "اطبع!", "تاكيد", "كود"},
       "After you confirm a booking, a confirmation page with a QR code is shown. You can print it from the Print button and bring it to your appointment.",
       "بعد تأكيد الحجز تظهر صفحة تأكيد فيها كود QR. تقدر تطبعها من زر «طباعة» وتاخدها معاك للموعد."},
  };
  return entries;
}

struct FaqHit {
  std::string id, answer;
  int score = 0;
};

namespace detail {
inline bool keywordMatches(const std::string& token, const std::string& kw) {
  if (token == kw) return true;
  const bool ascii = static_cast<unsigned char>(kw[0]) < 0x80;
  if (ascii) return kw.size() >= 5 && token.size() > kw.size() && token.compare(0, kw.size(), kw) == 0;  // plurals: "documents" ~ "document"
  return kw.size() >= 6 && token.find(kw) != std::string::npos;                                          // Arabic prefixes: "للدفع" ~ "دفع"
}
}  // namespace detail

inline std::optional<FaqHit> matchFaq(const std::string& question, const std::string& lang) {
  const std::vector<std::string> tokens = algo::text::tokenize(algo::text::normalize(question));
  std::optional<FaqHit> best;
  for (const FaqEntry& e : faqEntries()) {
    int score = 0;
    for (std::string kw : e.keywords) {
      int weight = 1;
      if (!kw.empty() && kw.back() == '!') {
        weight = 2;
        kw.pop_back();
      }
      kw = algo::text::normalize(kw);
      if (kw.empty()) continue;
      for (const std::string& t : tokens)
        if (detail::keywordMatches(t, kw)) {
          score += weight;
          break;
        }
    }
    if (score >= 2 && (!best || score > best->score)) best = FaqHit{e.id, lang == "ar" ? e.ar : e.en, score};
  }
  return best;
}

inline std::string faqFallback(const std::string& lang) {
  if (lang == "ar")
    return "مقدرتش ألاقي إجابة لسؤالك دلوقتي (المساعد الذكي غير متاح مؤقتاً). أقدر أساعدك في: الحجز، والدفع، والإلغاء وتغيير الموعد، ومتابعة الحجز، والمستندات، والرسوم، وأقرب موعد. جرّب تسأل عن واحد منهم.";
  return "I couldn't find an answer to that right now (the AI assistant is temporarily unavailable). I can help with: booking, payment, cancelling or rescheduling, tracking, documents, fees and the nearest appointment. Try asking about one of those.";
}

}  // namespace ai
