# AWS-to-ABRP SOC bridge

This isolated stack reads the freshest canonical SOC plus charging and plugged
state for one MOT vehicle from the existing VehicleState table and submits them
to the official ABRP v2 application telemetry endpoint once per minute. It does
not modify firmware, IoT rules, the state-ingestion Lambda or another vehicle.

The initial deployment target is `ml-pilot-027`. The schedule defaults to
disabled so credentials and one manual invocation can be validated first.

## Secret contract

Create a dedicated Secrets Manager secret outside CloudFormation. Its JSON value
must be:

```json
{"apiKey":"<ABRP app/API key>","tlmToken":"<vehicle telemetry token>"}
```

Do not put either value in shell history, a CloudFormation parameter value,
repository file, Lambda environment variable or deployment log.

## Deployment sequence

1. Create the secret through the AWS console or a non-logging operator workflow.
2. Package and deploy `template.yaml` with the existing VehicleState table name,
   secret ARN, `VehicleId=ml-pilot-027` and `EnableSchedule=false`.
3. Invoke the Lambda manually while the vehicle has a SOC sample newer than five
   minutes. Confirm HTTP 2xx in the result and the SOC in ABRP.
4. Review CloudWatch logs for metadata only; the function never logs secrets or
   the outgoing headers.
5. Update the stack with `EnableSchedule=true`.

The source priority is `display/soc`, `bms/soc_display`, then
`bms/standard_soc`; the freshest valid value wins. Repeated and stale samples are
not sent. The checkpoint table is retained on stack deletion so an accidental
redeploy cannot replay the last accepted sample.

`charging/is_charging` and `charging/plugged` are both required and must be
fresh. They map to the ABRP v2 `chargingState` contract as follows:

- active charging: `CHARGING_UNKNOWN`;
- plugged but not actively charging: `PLUGGED_IN`;
- unplugged: `NOT_CHARGING`.

The SOC and charging state keep their own source timestamps. Missing or stale
state fails closed instead of inferring a cable or charging condition.

Rollback is limited to setting `EnableSchedule=false`. It does not interrupt AWS
ingestion, the portal or adapter operation.

## Manual SOC mode

`EnableManualSocEntry=true` switches this one-vehicle bridge from adapter state
to an authenticated portal value stored in the retained checkpoint table. The
separate HTTP API accepts `GET` and `PUT` only for the configured `VehicleId` and
only when the Cognito subject has an `ACTIVE` `OWNER` row in
`UserVehicleAccess`. ABRP credentials never reach the browser.

Manual mode sends SOC only. In particular, it does not reuse charging, cable or
power values left behind by an inactive adapter. The feature-gated portal menu
opens a dedicated page whose form remains available for repeated readings; it
does not interrupt other dashboard screens with a timed dialog. The bridge stops
sending a manual value after `ManualSocMaxAgeSeconds` (24 hours by default). Setting
`EnableManualSocEntry=false` restores the existing automatic vehicle-state path.
