use thiserror::Error;

pub type Result<T> = std::result::Result<T, CoreError>;

#[derive(Debug, Error)]
pub enum CoreError {
    #[error("I/O error: {0}")]
    Io(#[from] std::io::Error),

    #[error("ZIP error: {0}")]
    Zip(#[from] zip::result::ZipError),

    #[error("JSON error: {0}")]
    Json(#[from] serde_json::Error),

    #[error("XML error: {0}")]
    Xml(#[from] quick_xml::Error),

    #[error("SQLite error: {0}")]
    Sqlite(#[from] rusqlite::Error),

    #[error("invalid container: {0}")]
    InvalidContainer(String),

    #[error("unsupported format major version {found}; supported major version is {supported}")]
    UnsupportedFormatMajor { found: u16, supported: u16 },

    #[error("manifest hash mismatch for entry '{entry}'")]
    HashMismatch { entry: String },

    #[error("unsafe path in container: '{0}'")]
    UnsafePath(String),

    #[error("container limit exceeded: {0}")]
    LimitExceeded(String),

    #[error("storage error: {0}")]
    Storage(String),

    #[error("command error: {0}")]
    Command(String),

    #[error("formula error: {0}")]
    Formula(String),

    #[error("not found: {0}")]
    NotFound(String),

    #[error("invalid argument: {0}")]
    InvalidArgument(String),
}

impl CoreError {
    #[must_use]
    pub fn code(&self) -> i32 {
        match self {
            Self::Io(_) => 2,
            Self::Zip(_) => 3,
            Self::Json(_) | Self::Xml(_) => 4,
            Self::Sqlite(_) => 5,
            Self::InvalidContainer(_) => 10,
            Self::UnsupportedFormatMajor { .. } => 11,
            Self::HashMismatch { .. } => 12,
            Self::UnsafePath(_) => 13,
            Self::LimitExceeded(_) => 14,
            Self::Storage(_) => 20,
            Self::Command(_) => 30,
            Self::Formula(_) => 40,
            Self::NotFound(_) => 44,
            Self::InvalidArgument(_) => 50,
        }
    }
}
