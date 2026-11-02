// Turns an ApiRequestError into text in the current language. The server sends English messages;
// known codes have a translation under "errors.<CODE>", unknown ones fall back to the server text.
export function errorMessage(t, error) {
  if (!error) return '';
  const key = `errors.${error.code}`;
  const translated = t(key, { defaultValue: '' });
  if (translated) return translated;
  return error.message || t('errors.UNKNOWN');
}
