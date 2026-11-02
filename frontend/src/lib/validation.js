// Client-side checks that mirror the server rules. Every function returns an object of
// { field: "i18n.key" } errors (empty object = valid); the UI translates the keys.
import { addDaysIso, addMonthsIso, parseIso, todayIso } from './dates.js';

const EMAIL = /^[A-Za-z0-9._%+-]{1,64}@[A-Za-z0-9-]+(\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}$/;

export const isEmail = (v) => {
  const s = String(v || '').trim();
  return s.length >= 6 && s.length <= 150 && EMAIL.test(s) && !s.includes('..');
};
export const isPassword = (v) => {
  const s = String(v || '');
  return s.length >= 8 && s.length <= 128 && /[A-Za-z\u0080-\uFFFF]/.test(s) && /[0-9]/.test(s);
};
export const isPersonName = (v) => {
  const chars = Array.from(String(v || '').trim());
  return chars.length >= 2 && chars.length <= 120 && !chars.some((c) => c.codePointAt(0) < 32);
};
export const isPassport = (v) => /^[A-Z0-9]{6,12}$/.test(String(v || ''));
export const isPhone = (v) => {
  const s = String(v || '');
  return /^[0-9+\-() ]{6,20}$/.test(s) && (s.match(/[0-9]/g) || []).length >= 6;
};

export function validateLogin(values) {
  const e = {};
  if (!isEmail(values.email)) e.email = 'validation.email';
  if (!values.password) e.password = 'validation.required';
  return e;
}

export function validateRegister(values) {
  const e = {};
  if (!isPersonName(values.fullName)) e.fullName = 'validation.name';
  if (!isEmail(values.email)) e.email = 'validation.email';
  if (!isPassword(values.password)) e.password = 'validation.password';
  if (values.confirmPassword !== values.password) e.confirmPassword = 'validation.passwordMatch';
  if (values.phone && !isPhone(values.phone)) e.phone = 'validation.phone';
  return e;
}

// opts.today (ISO) and opts.appointmentDate (ISO) come from the wizard.
export function validateApplicant(values, opts = {}) {
  const e = {};
  const today = opts.today || todayIso();
  if (!isPersonName(values.fullName)) e.fullName = 'validation.name';
  if (!isPassport(String(values.passportNumber || '').trim().toUpperCase())) e.passportNumber = 'validation.passport';
  if (!isPersonName(values.nationality)) e.nationality = 'validation.nationality';

  const dob = parseIso(values.dateOfBirth);
  if (!dob) e.dateOfBirth = 'validation.date';
  else if (values.dateOfBirth >= today || values.dateOfBirth < addMonthsIso(today, -12 * 120)) e.dateOfBirth = 'validation.dob';

  if (values.gender && values.gender !== 'M' && values.gender !== 'F') e.gender = 'validation.gender';
  if (values.phone && !isPhone(values.phone)) e.phone = 'validation.phone';
  if (values.email && !isEmail(values.email)) e.email = 'validation.email';

  const appt = opts.appointmentDate;
  let reference = appt || today;
  if (values.travelDate) {
    if (!parseIso(values.travelDate)) e.travelDate = 'validation.date';
    else if (appt && (values.travelDate < appt || values.travelDate > addDaysIso(appt, 365))) e.travelDate = 'validation.travelDate';
    else reference = values.travelDate;
  }
  if (!parseIso(values.passportExpiry)) e.passportExpiry = 'validation.date';
  else if (values.passportExpiry < addMonthsIso(reference, 6)) e.passportExpiry = 'validation.passportExpiry';
  return e;
}
