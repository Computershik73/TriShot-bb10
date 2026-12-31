import bb.cascades 1.3

Page {
    titleBar: TitleBar { title: "TriShot" }
    ScrollView {
        Container {
            Header { title: shot.t("service") }
            Container {
                topPadding: ui.du(2); bottomPadding: ui.du(2); leftPadding: ui.du(2); rightPadding: ui.du(2)
                Label { text: shot.title; multiline: true; textStyle.base: SystemDefaults.TextStyles.BigText; textStyle.color: shot.ready ? ui.palette.primary : ui.palette.textOnPlain }
                Label { text: shot.details; multiline: true; visible: shot.details != ""; topMargin: 0 }
                Button {
                    property bool copied: false
                    visible: shot.trouble
                    text: (copied ? "✓ " : "") + shot.t("copylog")
                    onClicked: { shot.copyLog(); copied = true; }
                }
            }
            Header { title: shot.t("settings") }
            Container {
                topPadding: ui.du(2); bottomPadding: ui.du(2); leftPadding: ui.du(2); rightPadding: ui.du(2)
                Row { text: shot.t("tap"); on: shot.enabled; onChanged: shot.enabled = value }
                Row { text: shot.t("vibrate"); on: shot.vibrate; onChanged: shot.vibrate = value }
                Row { text: shot.t("sound"); on: shot.sound; onChanged: shot.sound = value }
            }
            Header { title: shot.t("try") }
            Container {
                topPadding: ui.du(2); bottomPadding: ui.du(4); leftPadding: ui.du(2); rightPadding: ui.du(2)
                Button {
                    horizontalAlignment: HorizontalAlignment.Fill
                    enabled: shot.ready && shot.countdown == 0
                    text: shot.countdown > 0 ? shot.t("in").replace("%1", shot.countdown) : shot.t("btn")
                    onClicked: shot.shootSoon()
                }
                Label { text: shot.t("note"); multiline: true; textStyle.base: SystemDefaults.TextStyles.SubtitleText }
            }
            Header { title: shot.t("about") }
            Container {
                topPadding: ui.du(2); bottomPadding: ui.du(4); leftPadding: ui.du(2); rightPadding: ui.du(2)
                Label { text: "TriShot " + shot.version; textStyle.base: SystemDefaults.TextStyles.TitleText }
                Label { text: shot.t("dev").replace("%1", "Computershik"); topMargin: 0 }
                Button { horizontalAlignment: HorizontalAlignment.Fill; text: shot.t("telegram").replace("%1", "@cmplog"); onClicked: shot.openLink("https://t.me/cmplog") }
                Button { horizontalAlignment: HorizontalAlignment.Fill; text: shot.t("source"); onClicked: shot.openLink("https://github.com/Computershik73/TriShot-bb10") }
                Label { text: shot.t("licence").replace("%1", "GPL-3.0"); textStyle.base: SystemDefaults.TextStyles.SubtitleText }
            }
        }
    }
}
