.pragma library

function pad(n) { return n < 10 ? "0" + n : "" + n }

function isoDate(d) { return d.getFullYear() + "-" + pad(d.getMonth() + 1) + "-" + pad(d.getDate()) }

function isoDateTime(d) { return isoDate(d) + "T" + pad(d.getHours()) + ":" + pad(d.getMinutes()) + ":00" }

function parse(iso) {
    if (!iso) return null
    var s = String(iso)
    if (s.length === 10) s += "T00:00:00"
    var m = s.match(/^(\d{4})-(\d{2})-(\d{2})T(\d{2}):(\d{2})(?::(\d{2}))?/)
    if (!m) return null
    return new Date(+m[1], +m[2] - 1, +m[3], +m[4], +m[5], +(m[6] || 0))
}

function time(iso) { var d = parse(iso); return d ? pad(d.getHours()) + ":" + pad(d.getMinutes()) : "" }

function addDays(d, n) { var r = new Date(d.getTime()); r.setDate(r.getDate() + n); return r }

function startOfWeek(d) { var r = new Date(d.getFullYear(), d.getMonth(), d.getDate()); var wd = (r.getDay() + 6) % 7; return addDays(r, -wd) }

function sameDay(a, b) { return a && b && a.getFullYear() === b.getFullYear() && a.getMonth() === b.getMonth() && a.getDate() === b.getDate() }

function mood(n) { return ["", "😞", "😕", "😐", "🙂", "😄"][n || 0] || "" }

function minutesBetween(a, b) { var x = parse(a), y = parse(b); return x && y ? Math.round((y - x) / 60000) : 0 }

function duration(min) {
    if (!min) return ""
    var h = Math.floor(min / 60), m = min % 60
    return h ? (m ? h + "h " + m + "m" : h + "h") : m + "m"
}
