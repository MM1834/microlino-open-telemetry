(function () {
  'use strict';

  const DAY_MS = 24 * 60 * 60 * 1000;

  function ageLabel(timestampMs, options = {}) {
    const at = Number(timestampMs || 0);
    const tr = options.translate || (value => value);
    const locale = options.locale || 'de-CH';
    const now = Number(options.now || Date.now());
    if (!Number.isFinite(at) || at <= 0) return tr('unbekannt');

    const ageMs = Math.max(0, now - at);
    const configuredAbsoluteAfterMs = Number(options.absoluteAfterMs);
    const absoluteAfterMs = Number.isFinite(configuredAbsoluteAfterMs)
      ? Math.max(0, configuredAbsoluteAfterMs)
      : DAY_MS;
    if (ageMs >= absoluteAfterMs) {
      const dateTimeOptions = options.fullYear
        ? { day: '2-digit', month: '2-digit', year: 'numeric', hour: '2-digit', minute: '2-digit' }
        : { dateStyle: 'short', timeStyle: 'short' };
      return new Intl.DateTimeFormat(locale, dateTimeOptions).format(new Date(at));
    }

    const seconds = Math.floor(ageMs / 1000);
    if (seconds < 5) return tr('gerade eben');
    if (seconds < 60) return tr(`vor ${seconds} s`);
    const minutes = Math.floor(seconds / 60);
    if (minutes < 60) return tr(`vor ${minutes} min`);
    return tr(`vor ${Math.floor(minutes / 60)} h`);
  }

  function status(timestampMs, staleAfterMs, options = {}) {
    const at = Number(timestampMs || 0);
    const tr = options.translate || (value => value);
    if (!Number.isFinite(at) || at <= 0) return tr('Stand: unbekannt');
    const now = Number(options.now || Date.now());
    const stale = now - at > Math.max(0, Number(staleAfterMs || 0));
    return `${tr('Stand:')} ${ageLabel(at, { ...options, now })} · ${tr(stale ? 'veraltet' : 'aktuell')}`;
  }

  window.MOTFreshness = Object.freeze({ DAY_MS, ageLabel, status });
}());
