## Help browser — `CHelpBrowser`

A `QWebEngineView` on its own off-the-record profile. QMapShack loads `doc/html/` from `file://` (`engine` is null) and sets Furo's
theme; QMapTool's `qthelp` handler serves `QHelpEngine::fileData()`.
`registerUrlScheme()` must run in both `main()`s before the `QApplication`. The destructor deletes the page
first: a profile deleted before its page is a Qt error. Theme colours are an injected `<style>`, rewritten on a palette change, never a reload.
