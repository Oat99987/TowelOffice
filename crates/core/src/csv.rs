pub fn parse_csv(input: &str) -> Vec<Vec<String>> {
    let mut rows = Vec::new();
    let mut row = Vec::new();
    let mut field = String::new();
    let mut chars = input.chars().peekable();
    let mut in_quotes = false;
    while let Some(ch) = chars.next() {
        match ch {
            '"' if in_quotes => {
                if chars.peek() == Some(&'"') {
                    field.push('"');
                    chars.next();
                } else {
                    in_quotes = false;
                }
            }
            '"' if !in_quotes => {
                in_quotes = true;
            }
            ',' if !in_quotes => {
                row.push(field.clone());
                field.clear();
            }
            '\n' if !in_quotes => {
                row.push(field.clone());
                field.clear();
                if !row.is_empty() {
                    rows.push(row.clone());
                }
                row.clear();
            }
            '\r' if !in_quotes => { /* ignore */ }
            _ => field.push(ch),
        }
    }
    if in_quotes {
        // tolerate unterminated quote
    }
    if !field.is_empty() || !row.is_empty() {
        row.push(field);
        rows.push(row);
    }
    rows
}

pub fn write_csv(rows: &[Vec<String>]) -> String {
    let mut out = String::new();
    for (i, row) in rows.iter().enumerate() {
        for (j, field) in row.iter().enumerate() {
            if j > 0 {
                out.push(',');
            }
            let needs_quote = field.contains(',')
                || field.contains('"')
                || field.contains('\n')
                || field.contains('\r');
            if needs_quote {
                out.push('"');
                out.push_str(&field.replace('"', "\"\""));
                out.push('"');
            } else {
                out.push_str(field);
            }
        }
        if i + 1 < rows.len() {
            out.push('\n');
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn round_trip() {
        let rows = vec![
            vec!["name".into(), "note".into()],
            vec!["Alice".into(), "Hello, \"world\"".into()],
        ];
        let csv = write_csv(&rows);
        let parsed = parse_csv(&csv);
        assert_eq!(parsed, rows);
    }
}
