#pragma once
// The text of the simulated e-mails (the in-app notifications are translated by the front-end from
// the event key and parameters). Pure functions, no database.
#include <map>
#include <string>

namespace notify {

using Params = std::map<std::string, std::string>;

struct EmailText {
  std::string subject, body;
};

inline std::string param(const Params& p, const std::string& key) {
  auto it = p.find(key);
  return it == p.end() ? std::string() : it->second;
}

inline std::string statusLabel(const std::string& s, bool ar) {
  struct Row { const char* key; const char* en; const char* arabic; };
  static const Row rows[] = {
      {"Submitted", "Submitted", "تم الإرسال"},
      {"PaymentPending", "Waiting for payment", "في انتظار الدفع"},
      {"Paid", "Paid", "تم الدفع"},
      {"DocumentsUnderReview", "Documents under review", "المستندات قيد المراجعة"},
      {"AdditionalDocumentsRequired", "More documents required", "مطلوب مستندات إضافية"},
      {"AppointmentConfirmed", "Appointment confirmed", "تم تأكيد الموعد"},
      {"Approved", "Approved", "تمت الموافقة"},
      {"Rejected", "Rejected", "مرفوض"},
      {"Cancelled", "Cancelled", "ملغي"},
  };
  for (const Row& r : rows)
    if (s == r.key) return ar ? r.arabic : r.en;
  return s;
}

inline std::string reasonLabel(const std::string& reason, bool ar) {
  if (reason == "CARD_DECLINED") return ar ? "تم رفض البطاقة" : "the card was declined";
  if (reason == "INSUFFICIENT_FUNDS") return ar ? "الرصيد غير كافٍ" : "insufficient funds";
  if (reason == "CARD_EXPIRED") return ar ? "البطاقة منتهية الصلاحية" : "the card has expired";
  if (reason == "INCORRECT_CVC") return ar ? "رمز التحقق (CVC) غير صحيح" : "the security code (CVC) is incorrect";
  return reason;
}

inline EmailText renderEmail(const std::string& event, const Params& p, const std::string& lang) {
  const bool ar = lang == "ar";
  const std::string ref = param(p, "reference");
  const std::string signoff = ar ? "\n\nSkyLink (نسخة تجريبية - هذه رسالة محاكاة)"
                                 : "\n\nSkyLink (prototype - this is a simulated e-mail)";
  EmailText t;
  if (event == "booking.created") {
    t.subject = ar ? "تم إنشاء الحجز " + ref : "Booking " + ref + " created";
    t.body = ar ? "تم إنشاء حجزك " + ref + " لموعد يوم " + param(p, "date") + " الساعة " + param(p, "time") +
                      ".\nالخطوة التالية: إتمام الدفع (محاكاة)."
                : "Your booking " + ref + " is created for " + param(p, "date") + " at " + param(p, "time") +
                      ".\nNext step: complete the payment (simulated).";
  } else if (event == "booking.rescheduled") {
    t.subject = ar ? "تم تغيير موعد الحجز " + ref : "Booking " + ref + " rescheduled";
    t.body = ar ? "الموعد الجديد للحجز " + ref + ": " + param(p, "date") + " الساعة " + param(p, "time") + "."
                : "The new appointment for booking " + ref + ": " + param(p, "date") + " at " + param(p, "time") + ".";
  } else if (event == "payment.success") {
    t.subject = ar ? "تم استلام الدفع للحجز " + ref : "Payment received for booking " + ref;
    t.body = ar ? "استلمنا دفعة بقيمة " + param(p, "amount") + " " + param(p, "currency") + " بالبطاقة المنتهية بـ " +
                      param(p, "last4") + " (محاكاة).\nرقم الإيصال: " + param(p, "providerRef")
                : "We received a payment of " + param(p, "amount") + " " + param(p, "currency") + " with the card ending " +
                      param(p, "last4") + " (simulated).\nReceipt number: " + param(p, "providerRef");
  } else if (event == "payment.failed") {
    t.subject = ar ? "فشل الدفع للحجز " + ref : "Payment failed for booking " + ref;
    t.body = ar ? "لم تنجح عملية الدفع: " + reasonLabel(param(p, "reason"), true) + ".\nيمكنك المحاولة مرة أخرى ببطاقة أخرى."
                : "The payment did not go through: " + reasonLabel(param(p, "reason"), false) + ".\nYou can try again with another card.";
  } else if (event == "support.joined") {
    const std::string agent = param(p, "agent");
    t.subject = ar ? "موظف دعم انضم لمحادثتك" : "A support agent joined your chat";
    t.body = ar ? "انضم " + agent + " من فريق الدعم إلى محادثتك. افتح المساعد في الموقع للرد." : agent + " from the support team joined your chat. Open the assistant on the site to reply.";
  } else if (event == "support.reply") {
    const std::string agent = param(p, "agent");
    t.subject = ar ? "رد جديد من الدعم" : "New reply from support";
    t.body = ar ? "رد عليك " + agent + " من فريق الدعم. افتح المساعد في الموقع لقراءة الرد." : agent + " from the support team replied. Open the assistant on the site to read the reply.";
  } else if (event == "reminder.appointment") {
    t.subject = ar ? "تذكير بموعدك غداً - الحجز " + ref : "Reminder: your appointment is coming up - booking " + ref;
    t.body = ar ? "موعدك يوم " + param(p, "date") + " الساعة " + param(p, "time") + ". أحضر المستندات الأصلية وجواز السفر."
                : "Your appointment is on " + param(p, "date") + " at " + param(p, "time") + ". Bring your passport and the original documents.";
  } else if (event.rfind("status.", 0) == 0) {
    const std::string st = event.substr(7);
    t.subject = (ar ? "تحديث الحجز " : "Booking ") + ref + (ar ? ": " : ": ") + statusLabel(st, ar);
    t.body = ar ? "أصبحت حالة حجزك " + ref + ": " + statusLabel(st, true) + "."
                : "Your booking " + ref + " is now: " + statusLabel(st, false) + ".";
    if (!param(p, "note").empty()) t.body += (ar ? "\nملاحظة: " : "\nNote: ") + param(p, "note");
  } else {
    t.subject = event;
    t.body = ref;
  }
  t.body += signoff;
  return t;
}

}  // namespace notify
