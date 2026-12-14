"""Shared native launch-switch semantics, without the archived probe pipeline."""


def runtime_audit_enabled(environment):
    selected = environment.get('SSX3_RUNTIME_AUDIT')
    if selected is not None:
        if selected not in ('0', '1'):
            raise ValueError('SSX3_RUNTIME_AUDIT must be 0 or 1')
        return selected == '1'
    return environment.get('SSX3_STARTUP_DEEP_VALIDATION') not in (None, '0')
