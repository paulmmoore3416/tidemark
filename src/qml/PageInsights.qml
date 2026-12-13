import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import "Util.js" as U

ScrollView {
    id: page
    contentWidth: availableWidth
    clip: true
    property int days: 90
    property var info: { backend.revision; return backend.insights(days) }
    property var heat: { backend.revision; return backend.heat(182) }
    property string digest: ""
    Connections {
        target: backend
        function onAiResult(kind, text, error) { if (kind === "digest" || kind === "ask") page.digest = error !== "" ? "⚠ " + error : text }
    }

    ColumnLayout {
        width: page.availableWidth
        spacing: 16
        PageHeader {
            Layout.fillWidth: true
            Layout.margins: 28
            Layout.bottomMargin: 0
            title: qsTr("Insights")
            subtitle: qsTr("Computed on this device from your own entries, calendar, tasks and habits.")
            ComboBox {
                model: [qsTr("30 days"), qsTr("90 days"), qsTr("1 year")]
                currentIndex: 1
                onActivated: (i) => page.days = [30, 90, 365][i]
            }
            Button { text: qsTr("Weekly digest"); onClicked: page.digest = backend.digestText(7) }
            Button { text: qsTr("AI review"); visible: backend.aiConfigured(); enabled: !backend.aiBusy; onClicked: backend.aiDigest() }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            spacing: 16
            Repeater {
                model: [
                    { label: qsTr("Current streak"), value: "" + (page.info.streak_current || 0) },
                    { label: qsTr("Longest streak"), value: "" + (page.info.streak_longest || 0) },
                    { label: qsTr("Words"), value: Number(page.info.total_words || 0).toLocaleString(Qt.locale(), "f", 0) },
                    { label: qsTr("Average mood"), value: page.info.mood_average ? Number(page.info.mood_average).toLocaleString(Qt.locale(), "f", 1) + " / 5" : "—" },
                    { label: qsTr("Mood trend"), value: page.info.mood_trend_per_week === undefined ? "—" : (page.info.mood_trend_per_week >= 0 ? "↗ +" : "↘ ") + Number(page.info.mood_trend_per_week).toLocaleString(Qt.locale(), "f", 2) + qsTr("/wk") }
                ]
                Card {
                    Layout.fillWidth: true
                    ColumnLayout {
                        width: parent.width
                        SectionTitle { text: modelData.label }
                        Label { text: modelData.value; font.pixelSize: 24; font.weight: Font.DemiBold; color: theme.foreground }
                    }
                }
            }
        }

        Card {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            ColumnLayout {
                width: parent.width
                spacing: 8
                SectionTitle { text: qsTr("Writing over the last 6 months") }
                Flow {
                    Layout.fillWidth: true
                    flow: Flow.TopToBottom
                    height: 7 * 15
                    spacing: 3
                    Repeater {
                        model: page.heat
                        Rectangle {
                            width: 12; height: 12; radius: 2
                            color: modelData.words === 0 ? Qt.rgba(1, 1, 1, 0.05)
                                 : Qt.rgba(Qt.color(theme.accent).r, Qt.color(theme.accent).g, Qt.color(theme.accent).b, Math.min(1, 0.25 + modelData.words / 600))
                            ToolTip.visible: hm.containsMouse
                            ToolTip.text: modelData.date + " · " + qsTr("%n words", "", modelData.words) + (modelData.mood > 0 ? " · " + U.mood(Math.round(modelData.mood)) : "")
                            MouseArea { id: hm; anchors.fill: parent; hoverEnabled: true }
                        }
                    }
                }
            }
        }

        Card {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            ColumnLayout {
                width: parent.width
                spacing: 8
                SectionTitle { text: qsTr("Mood and energy") }
                Item {
                    id: chart
                    Layout.fillWidth: true
                    Layout.preferredHeight: 160
                    property var series: page.info.series || []
                    function points(key) {
                        var pts = [], s = series, n = s.length
                        for (var i = 0; i < n; ++i) if (s[i][key] > 0) pts.push({ x: n > 1 ? i / (n - 1) * width : 0, y: height - (s[i][key] - 1) / 4 * height })
                        return pts
                    }
                    Repeater {
                        model: 5
                        Rectangle { y: index * chart.height / 4; width: chart.width; height: 1; color: Qt.rgba(1, 1, 1, 0.05) }
                    }
                    Repeater {
                        model: [{ key: "mood", color: theme.accent }, { key: "energy", color: theme.good }]
                        Item {
                            id: seriesItem
                            anchors.fill: parent
                            property color dotColor: modelData.color
                            property var pts: chart.points(modelData.key)
                            Repeater {
                                model: seriesItem.pts
                                Rectangle { x: modelData.x - 3; y: modelData.y - 3; width: 6; height: 6; radius: 3; color: seriesItem.dotColor }
                            }
                        }
                    }
                    Label { anchors.centerIn: parent; visible: (page.info.mood_samples || 0) === 0; text: qsTr("Rate mood and energy in your entries to see them here."); color: theme.muted }
                }
                RowLayout {
                    Label { text: "● " + qsTr("Mood"); color: theme.accent; font.pixelSize: 12 }
                    Label { text: "● " + qsTr("Energy"); color: theme.good; font.pixelSize: 12 }
                }
            }
        }

        Card {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            ColumnLayout {
                width: parent.width
                spacing: 8
                SectionTitle { text: qsTr("What moves your mood") }
                Label {
                    visible: (page.info.findings || []).length === 0
                    text: qsTr("Patterns appear after about a week of entries with a mood or energy rating. %1 rated days so far.").arg(page.info.mood_samples || 0)
                    color: theme.muted; wrapMode: Text.Wrap; Layout.fillWidth: true
                }
                Repeater {
                    model: page.info.findings || []
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Rectangle {
                            Layout.preferredWidth: 64; Layout.preferredHeight: 22; radius: 4
                            color: modelData.r > 0 ? Qt.rgba(Qt.color(theme.good).r, Qt.color(theme.good).g, Qt.color(theme.good).b, 0.25) : (modelData.r < 0 ? Qt.rgba(Qt.color(theme.bad).r, Qt.color(theme.bad).g, Qt.color(theme.bad).b, 0.25) : Qt.rgba(1, 1, 1, 0.08))
                            Label { anchors.centerIn: parent; text: modelData.strength; font.pixelSize: 11; color: theme.foreground }
                        }
                        Label { text: modelData.text; color: theme.foreground; wrapMode: Text.Wrap; Layout.fillWidth: true }
                        Label { text: modelData.r !== 0 ? "r=" + Number(modelData.r).toFixed(2) + " · n=" + modelData.n : "n=" + modelData.n; color: theme.muted; font.pixelSize: 11 }
                    }
                }
                Label { text: qsTr("Correlation is not causation — treat these as questions worth asking yourself."); color: theme.muted; font.pixelSize: 11; font.italic: true }
            }
        }

        Card {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            Layout.bottomMargin: 28
            ColumnLayout {
                width: parent.width
                spacing: 8
                SectionTitle { text: qsTr("Ask your journal") }
                RowLayout {
                    Layout.fillWidth: true
                    TextField { id: question; Layout.fillWidth: true; placeholderText: backend.aiConfigured() ? qsTr("When did I last feel really rested?") : qsTr("Set an AI endpoint in Settings to ask questions"); enabled: backend.aiConfigured(); onAccepted: backend.aiAsk(text) }
                    Button { text: qsTr("Ask"); enabled: backend.aiConfigured() && !backend.aiBusy; onClicked: backend.aiAsk(question.text) }
                }
                BusyIndicator { visible: backend.aiBusy; running: visible }
                Label { visible: page.digest !== ""; text: page.digest; textFormat: Text.MarkdownText; wrapMode: Text.Wrap; Layout.fillWidth: true; color: theme.foreground }
            }
        }
    }
}
