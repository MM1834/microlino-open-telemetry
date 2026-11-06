(function () {
  const KM_TO_MILES = 0.621371192237334;
  const METRIC = 'metric';
  const UK = 'uk';

  function normalize(value) {
    return String(value || '').toLowerCase() === UK ? UK : METRIC;
  }

  function finite(value) {
    if (value === null || value === undefined || value === '') return NaN;
    const parsed = Number(value);
    return Number.isFinite(parsed) ? parsed : NaN;
  }

  function number(value, locale, digits) {
    return value.toLocaleString(locale || undefined, {
      minimumFractionDigits: digits,
      maximumFractionDigits: digits
    });
  }

  function distance(km, system, locale, digits = 0) {
    const value = finite(km);
    if (!Number.isFinite(value)) return `-- ${normalize(system) === UK ? 'mi' : 'km'}`;
    const converted = normalize(system) === UK ? value * KM_TO_MILES : value;
    return `${number(converted, locale, digits)} ${normalize(system) === UK ? 'mi' : 'km'}`;
  }

  function speed(kmh, system, locale, digits = 0) {
    const value = finite(kmh);
    if (!Number.isFinite(value)) return `-- ${normalize(system) === UK ? 'mph' : 'km/h'}`;
    const converted = normalize(system) === UK ? value * KM_TO_MILES : value;
    return `${number(converted, locale, digits)} ${normalize(system) === UK ? 'mph' : 'km/h'}`;
  }

  function efficiency(kwhPer100Km, system, locale, digits = 2) {
    const value = finite(kwhPer100Km);
    if (!Number.isFinite(value) || value <= 0) {
      return `-- ${normalize(system) === UK ? 'mi/kWh' : 'kWh/100 km'}`;
    }
    const converted = normalize(system) === UK ? (100 * KM_TO_MILES) / value : value;
    return `${number(converted, locale, digits)} ${normalize(system) === UK ? 'mi/kWh' : 'kWh/100 km'}`;
  }

  function efficiencyDifference(personal, community, system, locale, digits = 2) {
    const own = finite(personal);
    const fleet = finite(community);
    if (!Number.isFinite(own) || !Number.isFinite(fleet) || own <= 0 || fleet <= 0) return '--';
    const normalized = normalize(system);
    const difference = normalized === UK
      ? ((100 * KM_TO_MILES) / own) - ((100 * KM_TO_MILES) / fleet)
      : own - fleet;
    return `${difference >= 0 ? '+' : ''}${number(difference, locale, digits)} ${normalized === UK ? 'mi/kWh' : 'kWh/100 km'}`;
  }

  window.MOTUnits = { METRIC, UK, normalize, distance, speed, efficiency, efficiencyDifference };
})();
