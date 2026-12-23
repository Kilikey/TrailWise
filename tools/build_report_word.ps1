# 把 build_report_doc.py 生成的 report.docx 用 Microsoft Word 更新目录/字段，
# 并另存为学校要求的 report.doc（Word 97-2003）与预览 report.pdf。
# 用法：powershell -NoProfile -ExecutionPolicy Bypass -File tools\build_report_word.ps1
param(
    [string]$ProjectDir = "D:\dev\travel"
)

$ErrorActionPreference = "Stop"
$docx = Join-Path $ProjectDir "docs\report\report.docx"
$doc = Join-Path $ProjectDir "docs\report\report.doc"
$pdf = Join-Path $ProjectDir "docs\report\report.pdf"
if (-not (Test-Path -LiteralPath $docx)) {
    throw "missing $docx — run tools\build_report_doc.py first"
}
$word = $null
$document = $null
try {
    # Stage 1: update fields / TOC in the editable .docx and save it.
    # (Do not combine this with SaveAs2 to .doc in the same Word instance on this machine:
    #  that made Word hang after the field update.)
    $word = New-Object -ComObject Word.Application
    $word.Visible = $false
    $word.DisplayAlerts = 0
    $document = $word.Documents.Open($docx, $false, $false, $false)
    $document.Fields.Update() | Out-Null
    if ($document.TablesOfContents.Count -gt 0) {
        $document.TablesOfContents.Item(1).Update() | Out-Null
    }
    $document.Repaginate() | Out-Null
    $document.Save() | Out-Null
    $document.Close($false) | Out-Null
    $document = $null
    $word.Quit() | Out-Null
    $word = $null

    # Stage 2: open the updated docx read-only, save legacy .doc, export preview PDF.
    # 0 = wdFormatDocument (Word 97-2003 .doc), 17 = wdFormatPDF
    $word = New-Object -ComObject Word.Application
    $word.Visible = $false
    $word.DisplayAlerts = 0
    $document = $word.Documents.Open($docx, $false, $true, $false)
    $document.SaveAs2($doc, 0) | Out-Null
    $document.ExportAsFixedFormat($pdf, 17) | Out-Null
    $document.Close($false) | Out-Null
    $document = $null
    $word.Quit() | Out-Null
    $word = $null
    Write-Host "wrote $doc"
    Write-Host "wrote $pdf"
}
finally {
    if ($document) { try { $document.Close($false) | Out-Null } catch {} }
    if ($word) { try { $word.Quit() | Out-Null } catch {} }
}
