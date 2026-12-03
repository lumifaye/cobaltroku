sub Main()
    idk = CreateObject("roIDK")
    if idk = invalid then
        print "Cobalt requires Roku OS with ARM64 IDK support."
        return
    end if
    idk.Start("pkg:/cobalt", [])
end sub
