use rusqlite::Connection;
use serde::{Deserialize, Serialize};

use crate::error::Result;

/// Storage interface for the Database app. The UI talks to this trait through
/// the FFI; the first implementation is SQLite. A custom engine can replace it
/// later without changes to the apps.
pub trait StorageEngine {
    fn name(&self) -> &str;
    fn execute(&self, sql: &str, params: &[SqlValue]) -> Result<u64>;
    fn query(&self, sql: &str, params: &[SqlValue]) -> Result<QueryResult>;
    fn begin(&self) -> Result<()>;
    fn commit(&self) -> Result<()>;
    fn rollback(&self) -> Result<()>;
    fn schema(&self) -> Result<Vec<TableInfo>>;
    fn integrity_check(&self) -> Result<Vec<String>>;
    fn compact(&self) -> Result<()>;
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(tag = "kind", content = "value", rename_all = "snake_case")]
pub enum SqlValue {
    Null,
    Integer(i64),
    Real(f64),
    Text(String),
    Blob(Vec<u8>),
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct QueryResult {
    pub columns: Vec<String>,
    pub rows: Vec<Vec<SqlValue>>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct TableInfo {
    pub name: String,
    pub columns: Vec<ColumnInfo>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct ColumnInfo {
    pub name: String,
    pub data_type: String,
    pub not_null: bool,
    pub primary_key: bool,
    pub default_value: Option<String>,
}

pub struct SqliteStorage {
    conn: Connection,
}

impl SqliteStorage {
    pub fn open(path: &std::path::Path) -> Result<Self> {
        let conn = Connection::open(path)?;
        conn.execute_batch("PRAGMA foreign_keys = ON;")?;
        Ok(Self { conn })
    }

    pub fn open_in_memory() -> Result<Self> {
        let conn = Connection::open_in_memory()?;
        conn.execute_batch("PRAGMA foreign_keys = ON;")?;
        Ok(Self { conn })
    }

    pub fn connection(&self) -> &Connection {
        &self.conn
    }
}

fn to_rusqlite_params(values: &[SqlValue]) -> Vec<Box<dyn rusqlite::types::ToSql>> {
    values
        .iter()
        .map(|v| -> Box<dyn rusqlite::types::ToSql> {
            match v {
                SqlValue::Null => Box::new(Option::<String>::None),
                SqlValue::Integer(i) => Box::new(*i),
                SqlValue::Real(f) => Box::new(*f),
                SqlValue::Text(s) => Box::new(s.clone()),
                SqlValue::Blob(b) => Box::new(b.clone()),
            }
        })
        .collect()
}

fn param_refs(params: &[Box<dyn rusqlite::types::ToSql>]) -> Vec<&dyn rusqlite::types::ToSql> {
    params.iter().map(std::convert::AsRef::as_ref).collect()
}

impl StorageEngine for SqliteStorage {
    fn name(&self) -> &'static str {
        "sqlite"
    }

    fn execute(&self, sql: &str, sql_params: &[SqlValue]) -> Result<u64> {
        let boxed = to_rusqlite_params(sql_params);
        let refs = param_refs(&boxed);
        let changed = self.conn.execute(sql, refs.as_slice())?;
        Ok(u64::try_from(changed).unwrap_or(0))
    }

    fn query(&self, sql: &str, sql_params: &[SqlValue]) -> Result<QueryResult> {
        let boxed = to_rusqlite_params(sql_params);
        let refs = param_refs(&boxed);
        let mut stmt = self.conn.prepare(sql)?;
        let column_names: Vec<String> = stmt
            .column_names()
            .iter()
            .map(|s| (*s).to_string())
            .collect();
        let mut rows_out = Vec::new();
        let mut rows = stmt.query(refs.as_slice())?;
        while let Some(row) = rows.next()? {
            let mut out_row = Vec::with_capacity(column_names.len());
            for i in 0..column_names.len() {
                let v = row.get_ref(i)?;
                let sv = match v {
                    rusqlite::types::ValueRef::Null => SqlValue::Null,
                    rusqlite::types::ValueRef::Integer(n) => SqlValue::Integer(n),
                    rusqlite::types::ValueRef::Real(n) => SqlValue::Real(n),
                    rusqlite::types::ValueRef::Text(t) => {
                        SqlValue::Text(String::from_utf8_lossy(t).into_owned())
                    }
                    rusqlite::types::ValueRef::Blob(b) => SqlValue::Blob(b.to_vec()),
                };
                out_row.push(sv);
            }
            rows_out.push(out_row);
        }
        Ok(QueryResult {
            columns: column_names,
            rows: rows_out,
        })
    }

    fn begin(&self) -> Result<()> {
        self.conn.execute_batch("BEGIN IMMEDIATE;")?;
        Ok(())
    }

    fn commit(&self) -> Result<()> {
        self.conn.execute_batch("COMMIT;")?;
        Ok(())
    }

    fn rollback(&self) -> Result<()> {
        self.conn.execute_batch("ROLLBACK;")?;
        Ok(())
    }

    fn schema(&self) -> Result<Vec<TableInfo>> {
        let mut stmt = self.conn.prepare(
            "SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%' ORDER BY name"
        )?;
        let names: Vec<String> = stmt
            .query_map([], |row| row.get(0))?
            .collect::<std::result::Result<Vec<_>, _>>()?;

        let mut tables = Vec::new();
        for name in names {
            let mut cstmt = self.conn.prepare(&format!("PRAGMA table_info('{name}')"))?;
            let cols = cstmt
                .query_map([], |row| {
                    Ok(ColumnInfo {
                        name: row.get(1)?,
                        data_type: row.get::<_, String>(2).unwrap_or_default(),
                        not_null: row.get::<_, i64>(3).unwrap_or(0) != 0,
                        default_value: row.get(4)?,
                        primary_key: row.get::<_, i64>(5).unwrap_or(0) != 0,
                    })
                })?
                .collect::<std::result::Result<Vec<_>, _>>()?;
            tables.push(TableInfo {
                name,
                columns: cols,
            });
        }
        Ok(tables)
    }

    fn integrity_check(&self) -> Result<Vec<String>> {
        let mut stmt = self.conn.prepare("PRAGMA integrity_check")?;
        let rows = stmt
            .query_map([], |row| row.get::<_, String>(0))?
            .collect::<std::result::Result<Vec<_>, _>>()?;
        Ok(rows)
    }

    fn compact(&self) -> Result<()> {
        self.conn.execute_batch("VACUUM;")?;
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn sqlite_basic_round_trip() {
        let db = SqliteStorage::open_in_memory().unwrap();
        db.execute(
            "CREATE TABLE items (id INTEGER PRIMARY KEY, name TEXT NOT NULL, qty INTEGER)",
            &[],
        )
        .unwrap();
        db.execute(
            "INSERT INTO items (name, qty) VALUES (?1, ?2)",
            &[SqlValue::Text("Widget".to_string()), SqlValue::Integer(3)],
        )
        .unwrap();
        let res = db
            .query("SELECT id, name, qty FROM items ORDER BY id", &[])
            .unwrap();
        assert_eq!(res.columns, vec!["id", "name", "qty"]);
        assert_eq!(res.rows.len(), 1);
        assert_eq!(res.rows[0][1], SqlValue::Text("Widget".to_string()));
        assert_eq!(res.rows[0][2], SqlValue::Integer(3));

        let schema = db.schema().unwrap();
        assert_eq!(schema.len(), 1);
        assert_eq!(schema[0].name, "items");
        assert_eq!(schema[0].columns.len(), 3);

        let integrity = db.integrity_check().unwrap();
        assert_eq!(integrity, vec!["ok".to_string()]);
    }
}
