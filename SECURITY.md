# Security policy

## Report a vulnerability

Open [Report a vulnerability][report] in the repository's **Security** tab. If the
form is unavailable, contact <support@permit.io>. Keep reports out of public issues
and pull requests.

Include the affected commit, operating system, compiler, Qt version, steps to reproduce,
and expected and actual behavior. Use synthetic users and resources. Redact API keys,
authorization headers, customer data and logs before sharing a report.

If a credential was exposed, contact its owner and arrange rotation immediately. Retain the
file name, commit and line number for investigation. Do not send the credential itself.

## Supported versions and disclosure

The current `main` branch is the supported source for security fixes. There are no
separately maintained release lines. Identify any older affected commits in the report.

Maintainers review the impact privately, coordinate a fix or mitigation and agree
on a disclosure date with the reporter. Please keep details private until that date.

## Protecting API requests

Store keys on a trusted server and grant only the permissions required. Keep TLS
verification enabled, control the API base URL in trusted configuration and avoid
logging raw error strings or response bodies. Install security updates for Qt and
its TLS backend through your system or Qt package manager.

[report]: https://github.com/permitio/permit-cpp/security/advisories/new
