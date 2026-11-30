# NTF-EMAIL-002 — Account-isolierte E-Mail-Bestätigung

## Ziel

Die Benachrichtigungsadresse ist unabhängig von der Cognito-/Login-Adresse. Eine
Bestätigung gilt für die Kombination aus Portal-Account und normalisierter
Benachrichtigungsadresse:

- die erste Verwendung einer Adresse in einem Account erfordert eine Bestätigung;
- weitere Fahrzeuge desselben Accounts dürfen dieselbe bestätigte Adresse ohne
  zweite Bestätigung verwenden;
- unterschiedliche Adressen desselben Accounts werden unabhängig bestätigt;
- dieselbe Adresse in einem anderen Account muss dort separat bestätigt werden;
- Laufzeitlogik sucht oder übernimmt keine Bestätigung aus einem anderen Account.

## Ursache

Der bisherige zentrale SNS-Topic besitzt technisch höchstens ein E-Mail-
Abonnement je Endpoint. Gleichzeitig war der Filter-Schlüssel pro
Account/Fahrzeug/Adresse gebildet. Beim zweiten Fahrzeug lieferte SNS deshalb
keine neue Bestätigung, der zusätzliche Filter wurde aber ebenfalls nicht
registriert. Ein bestehender Datensatz mit derselben Adresse, aber ohne
Subscription-ARN, löste beim blossen Aktivieren zudem keinen neuen Subscribe-
Aufruf aus.

## Umsetzung

- Ein DynamoDB-GSI `user-email-index` erlaubt ausschliesslich die Query nach
  `userSub + email`; es gibt keine accountübergreifende Endpoint-Suche.
- Neue erstmalige Account-/Adress-Kombinationen verwenden einen deterministisch
  benannten, account-isolierten SNS-Topic und erhalten die normale AWS-
  Bestätigungsmail.
- Ein vorhandenes bestätigtes Abonnement desselben Accounts wird für weitere
  Fahrzeuge wiederverwendet. Die Fahrzeuge teilen dafür denselben opaken
  Account-/Adress-Empfängerschlüssel und benötigen keinen zweiten Filter.
- Unterschiedliche Adressen bleiben getrennte SNS-Abonnements. Gleiche Adressen
  verschiedener Accounts liegen auf verschiedenen Topics und bestätigen daher
  unabhängig.
- Bestehende zentrale Abonnements bleiben gültig. Neue Preference-Datensätze
  speichern ihren tatsächlichen Topic; alle Notification-Pfade veröffentlichen
  pro Preference auf diesen Topic und fallen für Altbestände auf den bisherigen
  zentralen Topic zurück.
- Eine aktivierte Adresse ohne Subscription-ARN wird repariert, auch wenn sich
  der Adresstext gegenüber dem vorherigen Datensatz nicht geändert hat.

## Validierung

- bestehende Notification-Suite;
- gleiche bestätigte Adresse bei zwei Fahrzeugen desselben Accounts: keine neue
  Subscription, bestätigter Zustand und erweiterter Filter;
- gleiche Adresse in einem anderen Account: eigener Topic und neue Bestätigung;
- neue Adresse: eigener Subscribe-Pfad;
- bestehende bestätigte Abonnements und zentrale Topic-Zustellung bleiben
  rückwärtskompatibel.

## Status

Repository-Implementierung, Tests und die kontrollierte AWS-Bereitstellung sind
abgeschlossen. Das breite CloudFormation-Change-Set wurde wegen zusätzlicher
dynamischer Abhängigkeitsänderungen nicht ausgeführt und gelöscht. Stattdessen
wurden ausschliesslich der neue GSI, die dafür benötigten IAM-Rechte sowie die
beiden Notification-Lambdas aktualisiert.

Die kontrollierte Reparatur von `mot-lite-c429d6` übernahm innerhalb desselben
Accounts das bereits bestätigte Abonnement von `pioneer-lilygo`. Beide Datensätze
sind bestätigt und verwenden denselben Empfängerschlüssel; es wurde deshalb
absichtlich keine zweite AWS-Bestätigungsmail ausgelöst. Die bestehenden
Benachrichtigungsschalter von `mot-lite-c429d6` blieben aktiv. GSI und Lambdas
sind gesund, das Abonnement ist bestätigt und die Abschlusskontrolle fand keine
Lambda-Fehler.

Vor der Bereitstellung wurden die bisherigen Lambda-Pakete und IAM-Richtlinien
verschlüsselt unter
`s3://mot-dev-artifacts-002581114110-eu-north-1/notifications/ntf-email-002-20260925/`
gesichert. Damit kann die isolierte Änderung unabhängig zurückgerollt werden.
Die lokale CloudFormation-Vorlage enthält den Sollzustand für eine spätere
kontrollierte Stack-Reconciliation.
