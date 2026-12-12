use crate::error::{CoreError, Result};

#[derive(Debug, Clone, PartialEq)]
pub enum ValidationRule {
    Required,
    MinNumber(f64),
    MaxNumber(f64),
    MaxLength(usize),
    OneOf(Vec<String>),
    CustomFormula(String),
}

#[derive(Debug, Clone, PartialEq)]
pub struct ValidationResult {
    pub ok: bool,
    pub message: String,
}

impl ValidationResult {
    #[must_use]
    pub fn ok() -> Self {
        Self {
            ok: true,
            message: String::new(),
        }
    }
    #[must_use]
    pub fn fail(msg: impl Into<String>) -> Self {
        Self {
            ok: false,
            message: msg.into(),
        }
    }
}

pub fn validate_text(value: &str, rules: &[ValidationRule]) -> Result<ValidationResult> {
    for rule in rules {
        match rule {
            ValidationRule::Required => {
                if value.trim().is_empty() {
                    return Ok(ValidationResult::fail("Value is required."));
                }
            }
            ValidationRule::MaxLength(n) => {
                if value.chars().count() > *n {
                    return Ok(ValidationResult::fail(format!(
                        "Value exceeds maximum length of {n}."
                    )));
                }
            }
            ValidationRule::OneOf(options) => {
                if !options.iter().any(|o| o == value) {
                    return Ok(ValidationResult::fail("Value is not in the allowed list."));
                }
            }
            ValidationRule::MinNumber(_)
            | ValidationRule::MaxNumber(_)
            | ValidationRule::CustomFormula(_) => {
                // Numeric rules are validated via validate_number; custom
                // formulas are evaluated by the formula engine in context.
            }
        }
    }
    Ok(ValidationResult::ok())
}

pub fn validate_number(value: f64, rules: &[ValidationRule]) -> Result<ValidationResult> {
    for rule in rules {
        match rule {
            ValidationRule::MinNumber(min) => {
                if value < *min {
                    return Ok(ValidationResult::fail(format!("Value must be >= {min}.")));
                }
            }
            ValidationRule::MaxNumber(max) => {
                if value > *max {
                    return Ok(ValidationResult::fail(format!("Value must be <= {max}.")));
                }
            }
            ValidationRule::Required
            | ValidationRule::MaxLength(_)
            | ValidationRule::OneOf(_)
            | ValidationRule::CustomFormula(_) => {}
        }
    }
    Ok(ValidationResult::ok())
}

pub fn parse_rule(name: &str, arg: &str) -> Result<ValidationRule> {
    match name {
        "required" => Ok(ValidationRule::Required),
        "min" => arg
            .parse::<f64>()
            .map(ValidationRule::MinNumber)
            .map_err(|_| CoreError::InvalidArgument("invalid min".into())),
        "max" => arg
            .parse::<f64>()
            .map(ValidationRule::MaxNumber)
            .map_err(|_| CoreError::InvalidArgument("invalid max".into())),
        "maxlen" => arg
            .parse::<usize>()
            .map(ValidationRule::MaxLength)
            .map_err(|_| CoreError::InvalidArgument("invalid maxlen".into())),
        "oneof" => Ok(ValidationRule::OneOf(
            arg.split('|')
                .map(|s| s.trim().to_string())
                .filter(|s| !s.is_empty())
                .collect(),
        )),
        "formula" => Ok(ValidationRule::CustomFormula(arg.to_string())),
        _ => Err(CoreError::InvalidArgument(format!("unknown rule: {name}"))),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn required_and_maxlen() {
        let rules = vec![ValidationRule::Required, ValidationRule::MaxLength(5)];
        assert!(!validate_text("", &rules).unwrap().ok);
        assert!(!validate_text("toolong", &rules).unwrap().ok);
        assert!(validate_text("ok", &rules).unwrap().ok);
    }
    #[test]
    fn number_range() {
        let rules = vec![
            ValidationRule::MinNumber(0.0),
            ValidationRule::MaxNumber(10.0),
        ];
        assert!(!validate_number(-1.0, &rules).unwrap().ok);
        assert!(validate_number(5.0, &rules).unwrap().ok);
    }
}
