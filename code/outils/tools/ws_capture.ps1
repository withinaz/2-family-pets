$ErrorActionPreference = 'Stop'
$out = 'C:\Herve\Download\esp32\montre\tools\ws_capture.log'
$sw = [IO.StreamWriter]::new($out, $false, [Text.Encoding]::UTF8)
$ws = New-Object System.Net.WebSockets.ClientWebSocket
$ws.Options.KeepAliveInterval = [TimeSpan]::FromSeconds(20)
$ct = [Threading.CancellationToken]::None
$ws.ConnectAsync([Uri]'wss://mempool.space/api/v1/ws', $ct).Wait(15000) | Out-Null
$msg = '{"action":"want","data":["mempool-blocks","blocks","stats"]}'
$b = [Text.Encoding]::UTF8.GetBytes($msg)
$ws.SendAsync([ArraySegment[byte]]::new($b), 'Text', $true, $ct).Wait(10000) | Out-Null
$buf = New-Object byte[] 262144
$seg = [ArraySegment[byte]]::new($buf)
$stop = (Get-Date).AddSeconds(900)
while ((Get-Date) -lt $stop) {
    $t = $ws.ReceiveAsync($seg, $ct)
    if (-not $t.Wait(30000)) { continue }
    $r = $t.Result
    if ($r.EndOfMessage -and $r.Count -gt 0) {
        $s = [Text.Encoding]::UTF8.GetString($buf, 0, $r.Count)
        $tag = @()
        if ($s -match '"block"\s*:') { $tag += 'BLOCK' }
        if ($s -match '"blocks"\s*:') { $tag += 'BLOCKS' }
        if ($s -match '"mempool-blocks"\s*:') { $tag += 'MB' }
        if ($s -match '"transactions"\s*:') { $tag += 'TX' }
        if ($s -match '"height"\s*:') { $tag += 'H' }
        $epoch = [int][double]::Parse((Get-Date -UFormat %s))
        $sw.WriteLine(('{0}|{1}|{2}|{3}' -f $epoch, $r.Count, ($tag -join ','), $s.Substring(0, [Math]::Min(220, $s.Length))))
        $sw.Flush()
    }
}
$sw.Close()
