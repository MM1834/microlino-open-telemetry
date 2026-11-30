# Documentation Map

> **Status:** Current routing index
>
> **Audience:** Maintainer, contributor and automation agent

Read the authoritative governance set first, then select only the row matching the
task. Follow links from that owner page instead of scanning adjacent directories.

| Task | Start with | Add only when needed |
|---|---|---|
| Current state or priorities | `governance/CURRENT_STATUS.md`, `governance/WORK_ORDER.md` | `governance/ENGINEERING_BACKLOG.md` |
| Product, function or value catalogue | `reference/mot-produkt-und-funktionskatalog.md` | `hardware/overview.md`, `dashboard/overview.md`, `api/mqtt-topics.md` |
| Firmware behaviour | `firmware/README.md` | Relevant subsystem page and source files |
| Remote OTA, remote configuration or managed backup | `architecture/remote-device-management.md` | `firmware/ota.md`, `firmware/backup-restore.md`, `architecture/aws-iot.md` |
| Local WebUI | `webui/overview.md` | Relevant feature page and firmware route |
| Private MQTT/SQL collection and Grafana | `tools/mqtt-envelope-bridge.md`, `tools/mqtt-mariadb-collector.md`, `tools/grafana-iobroker-mysql.md` | `api/mqtt-topics.md`, `firmware/mqtt.md`, `project/sprints/MQTT-001.md` |
| Authorized AWS to private MQTT bridge | `tools/aws-private-mqtt-bridge.md` | `architecture/aws-iot.md`, `tools/mqtt-envelope-bridge.md`, `project/sprints/AWS-MQTT-001.md` |
| Portal/dashboard | `dashboard/overview.md` | `architecture/authentication.md`, relevant portal source |
| Optional-service entitlements or subscriptions | `architecture/service-entitlements.md` | `governance/ENGINEERING_BACKLOG.md`, notification and administrator owner pages |
| AWS/backend | `architecture/aws-iot.md` | `api/`, `administrator/aws/`, relevant template or handler |
| Cognito and notification email delivery | `administrator/aws/email-delivery.md` | `project/sprints/SES-001.md`, foundation and notification templates |
| SMS notification approval and operations | `administrator/aws/sms-approvals.md` | `project/sprints/SMS-001.md`, notification template and admin CLI |
| Legacy MQTT forwarding | `tools/node-red-legacy-aws-forwarder.md` | AWS credential and onboarding docs |
| Authentication/onboarding architecture | `architecture/onboarding-authorization.md` | Active ONB sprint, `auth/`, backend source |
| Onboard a user, vehicle and adapter | `user/onboarding.md` | Device checklist, authorization architecture, active ONB sprint |
| Operate MOT Adapter, MOT Display and MOT Portal | `user/benutzerhandbuch.md` | `webui/overview.md`, `hardware/mot-display.md`, `dashboard/overview.md` |
| Hardware | `hardware/overview.md` | One board or wiring page |
| MOT Display product, compatibility, installation or local update | `hardware/mot-display.md` | `firmware/mot-display-c6/README.md`, `project/sprints/DISPLAY-WEBFLASH-001.md`, `project/sprints/DISPLAY-BLE-OTA-001.md` |
| 12-V battery monitor or tyre-pressure sensors | `hardware/local-vehicle-sensors.md` | `webui/local-devices.md`, `hardware/vehicle-board-power.md`, `project/sprints/DISPLAY-VEHICLE-12V-001.md` |
| Build/release/deployment | `development/release-process.md` | Relevant build/deployment page and active release record |
| Marketing and project poster | `marketing/project-poster.md` | `governance/CURRENT_STATUS.md`, `governance/WORK_ORDER.md` |
| Public landing page | `marketing/landing-page.md` | `project/sprints/WEB-002.md`, `development/release-process.md` |
| Validation | Relevant file under `testing/` | Exact sprint/release record |
| Historical audit | Git log for the relevant current owner path | Open the named older revision only |

Historical revisions do not override current code, accepted ADRs or governance
status.
