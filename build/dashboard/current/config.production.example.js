// Public browser configuration for the MOT production portal.
// Copy this file to config.js only in the hosted /dashboard/ directory.
window.MOT_CONFIG = {
  dataSource: { type: "aws-backend" },
  mqtt: { topicPrefix: "mot", vehicleId: "pioneer" },
  awsBackend: {
    apiBaseUrl: "https://yaugi9zu8l.execute-api.eu-north-1.amazonaws.com",
    onboardingApiBaseUrl: "https://3izicgmdxi.execute-api.eu-north-1.amazonaws.com",
    notificationApiBaseUrl: "https://llojj35e6e.execute-api.eu-north-1.amazonaws.com",
    abrpBridgeApiBaseUrl: "https://fnc2it251h.execute-api.eu-north-1.amazonaws.com",
    abrpManualSocVehicleIds: ["ml-pilot-027"],
    websocketUrl: "wss://pvmzhwb5c1.execute-api.eu-north-1.amazonaws.com/$default",
    pollingIntervalMs: 30000,
    heartbeatMs: 30000,
    maxReconnectAttempts: 5,
    reconnectDelaysMs: [5000, 15000, 60000, 120000, 300000]
  },
  auth: {
    region: "eu-north-1",
    userPoolId: "eu-north-1_vbMnyGtc0",
    clientId: "2ekjdine65i98tq6hhonce2gmq",
    issuer: "https://cognito-idp.eu-north-1.amazonaws.com/eu-north-1_vbMnyGtc0",
    authorizeEndpoint: "https://mot-dev-002581114110-eu-north-1.auth.eu-north-1.amazoncognito.com/oauth2/authorize",
    tokenEndpoint: "https://mot-dev-002581114110-eu-north-1.auth.eu-north-1.amazoncognito.com/oauth2/token",
    logoutEndpoint: "https://mot-dev-002581114110-eu-north-1.auth.eu-north-1.amazoncognito.com/logout",
    redirectUri: "https://www.microlino-open-telemetry.ch/dashboard/",
    logoutUri: "https://www.microlino-open-telemetry.ch/dashboard/",
    scopes: ["openid", "email", "profile"],
    rememberDays: 30
  },
  remoteOta: {
    // The page is production-visible only for this explicitly mapped reference
    // vehicle. The independent AWS job-creation gate remains fail-closed.
    enabled: true,
    apiBaseUrl: "https://q1uterm83g.execute-api.eu-north-1.amazonaws.com",
    targets: {
      "ml-pilot-025": "mot-esp32c6-4085d9",
      "pioneer": "mot-esp32c6-daa280",
      "ml-pilot-021": "mot-ml-ec18db",
      "ml-pilot-023": "mot-ml-a0aed9",
      "ml-pilot-026": "mot-ml-b8f6da",
      "ml-pilot-033": "mot-ml-78d9d9",
      "ml-pilot-034": "mot-ml-6c9fd9",
      "ml-pilot-035": "mot-ml-a492d9",
      "ml-pilot-038": "mot-ml-d42edb"
    }
  },
  vehicle: {
    name: "Microlino Pioneer",
    image: "img/microlino.jpeg",
    defaultRangeKmAt100: 140,
    defaultLocation: {
      enabled: true,
      latitude: 47.46198,
      longitude: 8.11068,
      label: "Default location"
    }
  },
  dashboard: {
    title: "MOT Dashboard",
    locale: "de-CH",
    vehicleOnlineSeconds: 120,
    vehicleStaleSeconds: 600,
    locationFreshnessMs: 60000
  }
};
