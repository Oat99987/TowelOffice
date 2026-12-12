use serde::{Deserialize, Serialize};

/// A minimal shared document model. App-specific models extend this via
/// typed content payloads serialized inside the container.
#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(tag = "type", rename_all = "snake_case")]
pub enum DocumentModel {
    Writer(WriterDocument),
    Spreadsheet(SpreadsheetDocument),
    Presentation(PresentationDocument),
    DesktopPublishing(DesktopPublishingDocument),
    Vector(VectorDocument),
    Database(DatabaseDocument),
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct WriterDocument {
    pub paragraphs: Vec<Paragraph>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct Paragraph {
    pub style: String,
    pub runs: Vec<Run>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct Run {
    pub text: String,
    #[serde(default)]
    pub bold: bool,
    #[serde(default)]
    pub italic: bool,
    #[serde(default)]
    pub underline: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct SpreadsheetDocument {
    pub sheets: Vec<Sheet>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
pub struct Sheet {
    pub name: String,
    pub columns: u32,
    pub rows: u32,
    #[serde(default)]
    pub cells: Vec<Cell>,
}

impl Default for Sheet {
    fn default() -> Self {
        Self {
            name: "Sheet1".to_string(),
            columns: 256,
            rows: 1024,
            cells: Vec::new(),
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct Cell {
    pub row: u32,
    pub col: u32,
    #[serde(default)]
    pub value: CellValue,
    #[serde(default)]
    pub formula: Option<String>,
    #[serde(default)]
    pub format: Option<String>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
#[serde(tag = "kind", content = "value", rename_all = "snake_case")]
pub enum CellValue {
    #[default]
    Empty,
    Text(String),
    Number(f64),
    Bool(bool),
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct PresentationDocument {
    #[serde(default)]
    pub slides: Vec<Slide>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct Slide {
    pub title: String,
    #[serde(default)]
    pub notes: String,
    #[serde(default)]
    pub elements: Vec<SlideElement>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(tag = "type", rename_all = "snake_case")]
pub enum SlideElement {
    TextBox {
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        text: String,
    },
    Image {
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        resource: String,
    },
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct DesktopPublishingDocument {
    #[serde(default)]
    pub pages: Vec<DtpPage>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct DtpPage {
    pub width_pt: f64,
    pub height_pt: f64,
    #[serde(default)]
    pub frames: Vec<DtpFrame>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(tag = "type", rename_all = "snake_case")]
pub enum DtpFrame {
    Text {
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        text: String,
    },
    Image {
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        resource: String,
    },
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct VectorDocument {
    #[serde(default)]
    pub width: f64,
    #[serde(default)]
    pub height: f64,
    #[serde(default)]
    pub layers: Vec<VectorLayer>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct VectorLayer {
    pub name: String,
    #[serde(default)]
    pub visible: bool,
    #[serde(default)]
    pub objects: Vec<VectorObject>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(tag = "type", rename_all = "snake_case")]
pub enum VectorObject {
    Rect {
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        fill: Option<String>,
        stroke: Option<String>,
    },
    Ellipse {
        cx: f64,
        cy: f64,
        rx: f64,
        ry: f64,
        fill: Option<String>,
        stroke: Option<String>,
    },
    Path {
        d: String,
        fill: Option<String>,
        stroke: Option<String>,
    },
    Text {
        x: f64,
        y: f64,
        text: String,
        font_family: String,
        font_size: f64,
    },
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct DatabaseDocument {
    /// Logical schema metadata; actual rows live in the storage engine (e.g. data/database.sqlite).
    pub tables: Vec<TableDef>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct TableDef {
    pub name: String,
    #[serde(default)]
    pub columns: Vec<ColumnDef>,
    #[serde(default)]
    pub primary_key: Vec<String>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Default)]
pub struct ColumnDef {
    pub name: String,
    pub data_type: String,
    #[serde(default)]
    pub nullable: bool,
    #[serde(default)]
    pub default_value: Option<String>,
}
