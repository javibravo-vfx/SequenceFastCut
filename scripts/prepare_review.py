"""Prepare an isolated build of the pinned Photo Lite Fast source for frame review."""
from pathlib import Path

src = Path('photo/app')
def patch(name, changes):
    path = src / name
    data = path.read_text(encoding='utf8')
    for old, new in changes:
        assert data.count(old) == 1, (name, old)
        data = data.replace(old, new)
    path.write_text(data, encoding='utf8')

patch('main.go', [
    ('appendUpdateMenu(menu)', ''),
    ('call(user,"SetTimer",hwnd,updateTimer,15000,0)', '''pendingFrame := true
    call(user,"SetTimer",hwnd,0x5fc1,80,0)'''),
    ('call(user, "DispatchMessageW", ptr(&m))', '''call(user, "DispatchMessageW", ptr(&m))
        if pendingFrame && current != "" && currentPixels() != nil {
            pendingFrame = false
            call(user, "KillTimer", hwnd, 0x5fc1)
            if !reviewMode {toggleReview()}
            if os.Getenv("SFC_REVIEW_TEST") == "1" && reviewMode {
                call(user,"PostMessageW",hwnd,0x10,0,0)
                os.WriteFile(os.Args[1]+".ready",[]byte("review"),0600)
            }
        }'''),
])
patch('review_windows.go', [
    ('writeNotes(current, d)', 'saveFrameNotes(current, d)'),
    ('writeNotes(reviewPaths[path], d)', 'saveFrameNotes(reviewPaths[path], d)'),
])
with (src / "review_windows.go").open("a",encoding="utf8") as f:
    f.write('''
func saveFrameNotes(path string, d *reviewDoc) error {
    if err := writeNotes(path,d); err != nil { return err }
    if len(os.Args)<2 || docKey(path)!=docKey(os.Args[1]) {return nil}
    dest:=path+".preview.png"
    os.Remove(dest)
    if len(d.Marks)==0 {return nil}
    marks:=snapshot(d.Marks)
    r:=req(path,true)
    resultCh:=make(chan error,1)
    go func(){
        runtime.LockOSThread()
        defer runtime.UnlockOSThread()
        if failed(call(ole,"CoInitializeEx",0,0)){resultCh<-fmt.Errorf("COM initialization failed");return}
        defer call(ole,"CoUninitialize")
        p:=composite(decode(r,0),marks)
        if p==nil {resultCh<-fmt.Errorf("could not render frame preview");return}
        resultCh<-writeReview(dest,p,exportPNG)
    }()
    return <-resultCh
}
''')
