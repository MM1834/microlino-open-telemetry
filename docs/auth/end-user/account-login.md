# Account login

> **Status:** Current controlled-beta login and recovery boundary.

The portal uses Amazon Cognito for browser authentication. Public
self-registration is disabled; an administrator creates and invites beta
accounts.

Users sign in with their email address and password. Cognito stores the email
login alias and `email_verified` as separate attributes. The invitation-based
administrator path must set both, otherwise login can work while password
recovery fails. A later email-address change still requires normal Cognito
verification before it becomes the recovery channel.
