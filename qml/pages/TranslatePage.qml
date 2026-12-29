import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    readonly property bool wideLayout: width >= 540
    readonly property bool compactBar: width < 580
    property string pickerSide: "" // "" | "source" | "target"
    property bool showHistory: false

    function dg(val) {
        void(i18n.isPersian); void(i18n.persianDigits)
        return i18n.digits(val)
    }

    function langName(code) {
        return translateModule.languageName(code, i18n.isPersian)
    }

    function posLabel(pos) {
        if (!i18n.isPersian) return pos
        const p = (pos || "").toLowerCase()
        if (p === "noun") return "اسم"
        if (p === "verb") return "فعل"
        if (p === "adjective") return "صفت"
        if (p === "adverb") return "قید"
        if (p === "pronoun") return "ضمیر"
        if (p === "preposition") return "حرف اضافه"
        if (p === "conjunction") return "حرف ربط"
        if (p === "interjection") return "صوت"
        return pos
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        // =====================================================================
        // TOP TOOLBAR: Source Picker <-> Swap <-> Target Picker | Quick Actions
        // =====================================================================
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 30
            spacing: 6

            // Source Language Selector Pill
            Rectangle {
                Layout.preferredHeight: 28
                Layout.preferredWidth: Math.min(root.compactBar ? 128 : 168, srcBtnRow.implicitWidth + 18)
                radius: 8
                color: root.pickerSide === "source"
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                       : (srcBtnMa.containsMouse ? theme.hover : theme.fill)
                border.width: 1
                border.color: root.pickerSide === "source"
                              ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.48)
                              : theme.hairline

                Row {
                    id: srcBtnRow
                    anchors.centerIn: parent
                    spacing: 5
                    AtollIcon {
                        name: "globe"; width: 12; height: 12
                        color: root.pickerSide === "source" ? theme.accent : theme.textSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        text: {
                            if (translateModule.sourceLang === "auto" && translateModule.detectedLang.length > 0)
                                return root.langName(translateModule.detectedLang) + " · " + i18n.s.translateAutoShort
                            return root.langName(translateModule.sourceLang)
                        }
                        color: theme.textPrimary
                        font.pixelSize: 11; font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                        elide: Text.ElideRight
                        width: Math.min(implicitWidth, root.compactBar ? 86 : 126)
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    AtollIcon {
                        name: root.pickerSide === "source" ? "chevron-up" : "chevron-down"
                        width: 10; height: 10; color: theme.textTertiary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }

                MouseArea {
                    id: srcBtnMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.showHistory = false
                        root.pickerSide = (root.pickerSide === "source") ? "" : "source"
                    }
                }
            }

            // Swap Source <-> Target Button
            Rectangle {
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                radius: 8
                color: swapMa.containsMouse ? theme.fillSelected : theme.fill
                border.width: 1; border.color: swapMa.containsMouse ? theme.accent : theme.hairline

                AtollIcon {
                    anchors.centerIn: parent; name: "swap"; width: 13; height: 13
                    color: swapMa.containsMouse ? theme.accent : theme.textSecondary
                }

                MouseArea {
                    id: swapMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.pickerSide = ""
                        translateModule.swapLanguages()
                    }
                }
            }

            // Target Language Selector Pill
            Rectangle {
                Layout.preferredHeight: 28
                Layout.preferredWidth: Math.min(root.compactBar ? 120 : 156, dstBtnRow.implicitWidth + 18)
                radius: 8
                color: root.pickerSide === "target"
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                       : (dstBtnMa.containsMouse ? theme.hover : theme.fill)
                border.width: 1
                border.color: root.pickerSide === "target"
                              ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.48)
                              : theme.hairline

                Row {
                    id: dstBtnRow
                    anchors.centerIn: parent
                    spacing: 5
                    Rectangle {
                        width: 6; height: 6; radius: 3
                        anchors.verticalCenter: parent.verticalCenter
                        color: theme.accent
                    }
                    Text {
                        text: root.langName(translateModule.effectiveTargetLang || translateModule.targetLang)
                        color: theme.textPrimary
                        font.pixelSize: 11; font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                        elide: Text.ElideRight
                        width: Math.min(implicitWidth, root.compactBar ? 82 : 116)
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    AtollIcon {
                        name: root.pickerSide === "target" ? "chevron-up" : "chevron-down"
                        width: 10; height: 10; color: theme.textTertiary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }

                MouseArea {
                    id: dstBtnMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.showHistory = false
                        root.pickerSide = (root.pickerSide === "target") ? "" : "target"
                    }
                }
            }

            Item { Layout.fillWidth: true; Layout.minimumWidth: 2 }

            // Smart Bilingual Auto-Flip Chip (FA <-> EN when source is Auto)
            Rectangle {
                visible: translateModule.sourceLang === "auto" && !root.compactBar
                Layout.preferredHeight: 26
                Layout.preferredWidth: autoFlipTxt.implicitWidth + 14
                radius: 7
                color: translateModule.smartAutoFlip
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                       : theme.fill
                border.width: 1
                border.color: translateModule.smartAutoFlip
                              ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.36)
                              : theme.hairline

                Text {
                    id: autoFlipTxt
                    anchors.centerIn: parent
                    text: i18n.s.translateAutoFlip
                    color: translateModule.smartAutoFlip ? theme.accent : theme.textTertiary
                    font.pixelSize: 10; font.weight: Font.DemiBold
                    font.family: theme.persianFontFamily
                }
                MouseArea {
                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                    onClicked: translateModule.smartAutoFlip = !translateModule.smartAutoFlip
                }
            }

            // Paste & Translate Button
            Rectangle {
                Layout.preferredHeight: 26
                Layout.preferredWidth: pasteRow.implicitWidth + 14
                radius: 7
                color: pasteMa.containsMouse ? theme.hover : theme.fill
                border.width: 1; border.color: theme.hairline

                Row {
                    id: pasteRow; anchors.centerIn: parent; spacing: 4
                    AtollIcon { name: "clipboard"; width: 12; height: 12; color: theme.accent; anchors.verticalCenter: parent.verticalCenter }
                    Text {
                        visible: !root.compactBar
                        text: i18n.s.translatePaste
                        color: theme.textPrimary; font.pixelSize: 10; font.weight: Font.Medium
                        font.family: theme.persianFontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                MouseArea {
                    id: pasteMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.showHistory = false
                        root.pickerSide = ""
                        translateModule.pasteAndTranslate()
                    }
                }
            }

            // History Toggle Button
            Rectangle {
                Layout.preferredHeight: 26
                Layout.preferredWidth: histRow.implicitWidth + 14
                radius: 7
                color: root.showHistory
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                       : (histMa.containsMouse ? theme.hover : theme.fill)
                border.width: 1
                border.color: root.showHistory ? theme.accent : theme.hairline

                Row {
                    id: histRow; anchors.centerIn: parent; spacing: 4
                    AtollIcon {
                        name: "history"; width: 12; height: 12
                        color: root.showHistory ? theme.accent : theme.textSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        visible: translateModule.history.length > 0
                        text: root.dg(String(translateModule.history.length))
                        color: root.showHistory ? theme.accent : theme.textSecondary
                        font.pixelSize: 10; font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                MouseArea {
                    id: histMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.pickerSide = ""
                        root.showHistory = !root.showHistory
                    }
                }
            }
        }

        // =====================================================================
        // INLINE LANGUAGE PICKER DRAWER (Never clipped by overlay bounds)
        // =====================================================================
        Rectangle {
            visible: root.pickerSide.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(118, langFlow.implicitHeight + 18)
            radius: 11
            color: theme.fill
            border.width: 1
            border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.36)

            Flickable {
                id: langPickFlick
                anchors.fill: parent
                anchors.margins: 8
                contentWidth: width
                contentHeight: langFlow.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Flow {
                    id: langFlow
                    width: langPickFlick.width
                    spacing: 5

                    Repeater {
                        model: translateModule.languages
                        delegate: Rectangle {
                            readonly property bool isTargetPicker: root.pickerSide === "target"
                            readonly property bool hidden: isTargetPicker && modelData.code === "auto"
                            readonly property bool selected: isTargetPicker
                                                           ? (translateModule.targetLang === modelData.code)
                                                           : (translateModule.sourceLang === modelData.code)

                            visible: !hidden
                            width: hidden ? 0 : (lpTxt.implicitWidth + 16)
                            height: hidden ? 0 : 24
                            radius: 7
                            color: selected
                                   ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.22)
                                   : (lpMa.containsMouse ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55))
                            border.width: 1
                            border.color: selected ? theme.accent : theme.hairline

                            Text {
                                id: lpTxt
                                anchors.centerIn: parent
                                text: i18n.isPersian ? modelData.nameFa : modelData.nameEn
                                color: selected ? theme.accent : theme.textPrimary
                                font.pixelSize: 10
                                font.weight: selected ? Font.DemiBold : Font.Normal
                                font.family: theme.persianFontFamily
                            }
                            MouseArea {
                                id: lpMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (isTargetPicker)
                                        translateModule.targetLang = modelData.code
                                    else
                                        translateModule.sourceLang = modelData.code
                                    root.pickerSide = ""
                                }
                            }
                        }
                    }
                }
            }
        }

        // =====================================================================
        // MAIN WORKSPACE: DUAL-PANE TRANSLATE STUDIO (Responsive Wide & Stacked)
        // =====================================================================
        Flickable {
            id: studioFlick
            visible: !root.showHistory
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: root.wideLayout ? height : Math.max(height, 340)
            interactive: !root.wideLayout
            boundsBehavior: Flickable.StopAtBounds

            GridLayout {
                width: studioFlick.width
                height: studioFlick.contentHeight
                columns: root.wideLayout ? 2 : 1
                columnSpacing: 10
                rowSpacing: 8

                // -------------------------------------------------------------
                // LEFT CARD: SOURCE TEXT INPUT
                // -------------------------------------------------------------
                Rectangle {
                    id: sourceCard
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: root.wideLayout ? Math.round((studioFlick.width - 10) * 0.5) : studioFlick.width
                    Layout.minimumHeight: root.wideLayout ? 120 : 150
                    radius: 13
                    color: theme.fill
                    border.width: 1
                    border.color: sourceInput.activeFocus
                                  ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
                                  : theme.hairline

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6

                        // Editable Multiline Input Area
                        Flickable {
                            id: srcInputFlick
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            contentWidth: width
                            contentHeight: Math.max(height, sourceInput.contentHeight + 8)
                            boundsBehavior: Flickable.StopAtBounds

                            TextArea {
                                id: sourceInput
                                width: srcInputFlick.width
                                height: Math.max(srcInputFlick.height, contentHeight + 8)
                                text: translateModule.sourceText
                                placeholderText: i18n.s.translatePlaceholder
                                placeholderTextColor: theme.textTertiary
                                color: theme.textPrimary
                                selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                selectedTextColor: theme.textPrimary
                                wrapMode: TextEdit.Wrap
                                selectByMouse: true
                                font.pixelSize: 13
                                font.family: theme.persianFontFamily
                                horizontalAlignment: translateModule.isRtlLang(
                                                         translateModule.sourceLang === "auto"
                                                             ? translateModule.detectedLang
                                                             : translateModule.sourceLang,
                                                         text)
                                                     ? TextEdit.AlignRight : TextEdit.AlignLeft
                                padding: 2
                                background: null

                                onActiveFocusChanged: {
                                    appController.textInputActive = activeFocus
                                    if (activeFocus) appController.activateWindow()
                                }
                                Component.onDestruction: if (activeFocus) appController.textInputActive = false

                                onTextChanged: {
                                    if (text !== translateModule.sourceText)
                                        translateModule.sourceText = text
                                }

                                Keys.onPressed: (ev) => {
                                    if ((ev.key === Qt.Key_Return || ev.key === Qt.Key_Enter)
                                        && (ev.modifiers & Qt.ControlModifier)) {
                                        translateModule.translateNow()
                                        ev.accepted = true
                                    }
                                }
                            }
                        }

                        // Spell Suggestion ("Did you mean...") Banner
                        Rectangle {
                            visible: translateModule.spellSuggestion.length > 0
                            Layout.fillWidth: true
                            Layout.preferredHeight: 24
                            radius: 7
                            color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.10)
                            border.width: 1
                            border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.28)

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8; anchors.rightMargin: 8
                                spacing: 5
                                Text {
                                    text: i18n.s.translateDidYouMean
                                    color: theme.textTertiary; font.pixelSize: 10
                                    font.family: theme.persianFontFamily
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: translateModule.spellSuggestion
                                    color: theme.accent; font.pixelSize: 10; font.weight: Font.DemiBold
                                    font.family: theme.persianFontFamily
                                    elide: Text.ElideRight
                                }
                            }
                            MouseArea {
                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                onClicked: translateModule.applySpellSuggestion()
                            }
                        }

                        // Source Footer: Pronunciation / Char Count / Clear / Translate Now
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 24
                            spacing: 6

                            Text {
                                Layout.fillWidth: true
                                text: {
                                    if (translateModule.sourceTranslit.length > 0)
                                        return "/" + translateModule.sourceTranslit + "/"
                                    return root.dg(String(translateModule.sourceText.length)) + " / " + root.dg("5000")
                                }
                                color: theme.textTertiary
                                font.pixelSize: 10
                                font.family: theme.fontFamily
                                elide: Text.ElideRight
                            }

                            // Clear Button
                            Rectangle {
                                visible: translateModule.sourceText.length > 0
                                Layout.preferredWidth: 24; Layout.preferredHeight: 24; radius: 7
                                color: clrMa.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.18) : "transparent"
                                AtollIcon {
                                    anchors.centerIn: parent; name: "close"; width: 11; height: 11
                                    color: clrMa.containsMouse ? theme.danger : theme.textTertiary
                                }
                                MouseArea {
                                    id: clrMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                    onClicked: translateModule.clearAll()
                                }
                            }

                            // Instant Translate Button
                            Rectangle {
                                Layout.preferredHeight: 24
                                Layout.preferredWidth: trBtnRow.implicitWidth + 16
                                radius: 7
                                color: translateModule.sourceText.trim().length > 0
                                       ? (trBtnMa.pressed ? Qt.darker(theme.accent, 1.12) : theme.accent)
                                       : theme.switchFill
                                opacity: translateModule.sourceText.trim().length > 0 ? 1.0 : 0.55

                                Row {
                                    id: trBtnRow; anchors.centerIn: parent; spacing: 4
                                    AtollIcon {
                                        name: "translate"; width: 11; height: 11
                                        color: translateModule.sourceText.trim().length > 0 ? "#11111B" : theme.textTertiary
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                    Text {
                                        text: i18n.s.translateAction
                                        color: translateModule.sourceText.trim().length > 0 ? "#11111B" : theme.textTertiary
                                        font.pixelSize: 10; font.weight: Font.DemiBold
                                        font.family: theme.persianFontFamily
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                }
                                MouseArea {
                                    id: trBtnMa; anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                    enabled: translateModule.sourceText.trim().length > 0
                                    onClicked: translateModule.translateNow()
                                }
                            }
                        }
                    }
                }

                // -------------------------------------------------------------
                // RIGHT CARD: TRANSLATED RESULT + TRANSLITERATION + DICTIONARY
                // -------------------------------------------------------------
                Rectangle {
                    id: resultCard
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: root.wideLayout ? Math.round((studioFlick.width - 10) * 0.5) : studioFlick.width
                    Layout.minimumHeight: root.wideLayout ? 120 : 150
                    radius: 13
                    color: theme.fill
                    border.width: 1
                    border.color: translateModule.errorText.length > 0
                                  ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.45)
                                  : (translateModule.translatedText.length > 0
                                     ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.30)
                                     : theme.hairline)

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6

                        Flickable {
                            id: outFlick
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            contentWidth: width
                            contentHeight: Math.max(height, outCol.implicitHeight)
                            boundsBehavior: Flickable.StopAtBounds

                            ColumnLayout {
                                id: outCol
                                width: outFlick.width
                                spacing: 7

                                // Empty Prompt
                                Item {
                                    visible: !translateModule.loading
                                             && translateModule.translatedText.length === 0
                                             && translateModule.errorText.length === 0
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: Math.max(84, outFlick.height - 8)

                                    Column {
                                        anchors.centerIn: parent
                                        spacing: 6
                                        AtollIcon {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            name: "translate"; width: 22; height: 22
                                            color: theme.textTertiary; opacity: 0.65
                                        }
                                        Text {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            text: i18n.s.translateOutputHint
                                            color: theme.textTertiary
                                            font.pixelSize: 11
                                            font.family: theme.persianFontFamily
                                        }
                                    }
                                }

                                // Loading Indicator
                                Row {
                                    visible: translateModule.loading && translateModule.translatedText.length === 0
                                    spacing: 6
                                    Layout.topMargin: 6
                                    Repeater {
                                        model: 3
                                        Rectangle {
                                            width: 6; height: 6; radius: 3
                                            color: theme.accent
                                            anchors.verticalCenter: parent.verticalCenter
                                            SequentialAnimation on opacity {
                                                running: translateModule.loading
                                                loops: Animation.Infinite
                                                PauseAnimation { duration: index * 140 }
                                                NumberAnimation { to: 0.25; duration: 360 }
                                                NumberAnimation { to: 1.0; duration: 360 }
                                            }
                                        }
                                    }
                                    Text {
                                        text: i18n.s.translating
                                        color: theme.textSecondary; font.pixelSize: 11
                                        font.family: theme.persianFontFamily
                                    }
                                }

                                // Network / API Error Box
                                Rectangle {
                                    visible: translateModule.errorText.length > 0
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: errCol.implicitHeight + 16
                                    radius: 9
                                    color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.12)
                                    border.width: 1
                                    border.color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.35)

                                    RowLayout {
                                        id: errCol
                                        anchors.fill: parent; anchors.margins: 8; spacing: 8
                                        Text {
                                            Layout.fillWidth: true
                                            text: translateModule.errorText
                                            color: theme.danger; font.pixelSize: 11
                                            font.family: theme.persianFontFamily
                                            wrapMode: Text.WordWrap
                                        }
                                        Rectangle {
                                            Layout.preferredHeight: 22
                                            Layout.preferredWidth: retryTxt.implicitWidth + 14
                                            radius: 6; color: theme.fillSelected
                                            Text { id: retryTxt; anchors.centerIn: parent; text: i18n.s.refresh; color: theme.textPrimary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: translateModule.translateNow() }
                                        }
                                    }
                                }

                                // Main Translated Output (Selectable!)
                                TextEdit {
                                    visible: translateModule.translatedText.length > 0
                                    Layout.fillWidth: true
                                    readOnly: true
                                    selectByMouse: true
                                    wrapMode: TextEdit.Wrap
                                    onActiveFocusChanged: {
                                        if (activeFocus) appController.activateWindow()
                                    }
                                    text: translateModule.translatedText
                                    color: theme.textPrimary
                                    selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                    selectedTextColor: theme.textPrimary
                                    font.pixelSize: 14
                                    font.weight: Font.Medium
                                    font.family: theme.persianFontFamily
                                    horizontalAlignment: translateModule.isRtlLang(
                                                             translateModule.effectiveTargetLang,
                                                             translateModule.translatedText)
                                                         ? TextEdit.AlignRight : TextEdit.AlignLeft
                                    opacity: translateModule.loading ? 0.65 : 1.0
                                }

                                // Transliteration / Romanization Subtitle
                                Text {
                                    visible: translateModule.transliteration.length > 0
                                    Layout.fillWidth: true
                                    text: translateModule.transliteration
                                    color: theme.textSecondary
                                    font.pixelSize: 11
                                    font.italic: true
                                    font.family: theme.fontFamily
                                    wrapMode: Text.WordWrap
                                    horizontalAlignment: translateModule.isRtlLang(
                                                             translateModule.effectiveTargetLang,
                                                             translateModule.translatedText)
                                                         ? Text.AlignRight : Text.AlignLeft
                                }

                                // Dictionary / Alternate Meanings Chips (click any term to copy!)
                                ColumnLayout {
                                    visible: translateModule.dictionary.length > 0
                                    Layout.fillWidth: true
                                    Layout.topMargin: 4
                                    spacing: 5

                                    Rectangle {
                                        Layout.fillWidth: true; Layout.preferredHeight: 1
                                        color: theme.hairline
                                    }

                                    Repeater {
                                        model: translateModule.dictionary
                                        delegate: ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 3

                                            Text {
                                                text: root.posLabel(modelData.pos)
                                                color: theme.accent
                                                font.pixelSize: 9; font.weight: Font.DemiBold
                                                font.family: theme.persianFontFamily
                                            }

                                            Flow {
                                                Layout.fillWidth: true
                                                spacing: 4

                                                Repeater {
                                                    model: modelData.terms
                                                    delegate: Rectangle {
                                                        height: 20
                                                        width: termTxt.implicitWidth + 12
                                                        radius: 6
                                                        color: termMa.containsMouse
                                                               ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.20)
                                                               : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                                                        border.width: 1
                                                        border.color: termMa.containsMouse ? theme.accent : theme.hairline

                                                        Text {
                                                            id: termTxt
                                                            anchors.centerIn: parent
                                                            text: modelData
                                                            color: theme.textPrimary
                                                            font.pixelSize: 10
                                                            font.family: theme.persianFontFamily
                                                        }
                                                        MouseArea {
                                                            id: termMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                                            onClicked: translateModule.copyText(modelData)
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // Result Footer: Google Translate Badge + Copy Button
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 24
                            spacing: 6

                            Rectangle {
                                Layout.preferredHeight: 20
                                Layout.preferredWidth: provTxt.implicitWidth + 12
                                radius: 5
                                color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                                border.width: 1; border.color: theme.hairline
                                Text {
                                    id: provTxt; anchors.centerIn: parent
                                    text: translateModule.loading ? i18n.s.translating : "Google Translate"
                                    color: translateModule.loading ? theme.accent : theme.textTertiary
                                    font.pixelSize: 9; font.weight: Font.Medium
                                    font.family: theme.persianFontFamily
                                }
                            }

                            Item { Layout.fillWidth: true }

                            // Copy Translation Button
                            Rectangle {
                                visible: translateModule.translatedText.length > 0
                                Layout.preferredHeight: 24
                                Layout.preferredWidth: copyRow.implicitWidth + 14
                                radius: 7
                                color: translateModule.copiedRecently
                                       ? Qt.rgba(theme.success.r, theme.success.g, theme.success.b, 0.20)
                                       : (copyMa.containsMouse ? theme.fillSelected : theme.switchFill)
                                border.width: 1
                                border.color: translateModule.copiedRecently ? theme.success : theme.hairline

                                Row {
                                    id: copyRow; anchors.centerIn: parent; spacing: 4
                                    AtollIcon {
                                        name: translateModule.copiedRecently ? "check" : "copy"
                                        width: 11; height: 11
                                        color: translateModule.copiedRecently ? theme.success : theme.textPrimary
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                    Text {
                                        text: translateModule.copiedRecently ? i18n.s.copied : i18n.s.copy
                                        color: translateModule.copiedRecently ? theme.success : theme.textPrimary
                                        font.pixelSize: 10; font.weight: Font.Medium
                                        font.family: theme.persianFontFamily
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                }
                                MouseArea {
                                    id: copyMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                    onClicked: translateModule.copyTranslation()
                                }
                            }
                        }
                    }
                }
            }
        }

        // =====================================================================
        // HISTORY PANEL (When History toggle is active)
        // =====================================================================
        Rectangle {
            visible: root.showHistory
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 13
            color: theme.fill
            border.width: 1; border.color: theme.hairline

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 24
                    spacing: 8

                    Text {
                        text: i18n.s.translateHistory
                        color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                    }
                    Item { Layout.fillWidth: true }
                    Rectangle {
                        visible: translateModule.history.length > 0
                        Layout.preferredHeight: 22
                        Layout.preferredWidth: clrHstTxt.implicitWidth + 14
                        radius: 6
                        color: clrHstMa.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.18) : theme.switchFill
                        Text {
                            id: clrHstTxt; anchors.centerIn: parent
                            text: i18n.s.clear
                            color: clrHstMa.containsMouse ? theme.danger : theme.textSecondary
                            font.pixelSize: 10; font.family: theme.persianFontFamily
                        }
                        MouseArea {
                            id: clrHstMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                            onClicked: translateModule.clearHistory()
                        }
                    }
                }

                Item {
                    visible: translateModule.history.length === 0
                    Layout.fillWidth: true; Layout.fillHeight: true
                    Text {
                        anchors.centerIn: parent
                        text: i18n.s.translateNoHistory
                        color: theme.textTertiary; font.pixelSize: 11
                        font.family: theme.persianFontFamily
                    }
                }

                ListView {
                    visible: translateModule.history.length > 0
                    Layout.fillWidth: true; Layout.fillHeight: true
                    clip: true; spacing: 5
                    model: translateModule.history

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 46
                        radius: 9
                        color: hstRowHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.45)
                        border.width: 1; border.color: theme.hairline

                        HoverHandler { id: hstRowHover }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10; anchors.rightMargin: 8
                            spacing: 8

                            Rectangle {
                                Layout.preferredHeight: 20
                                Layout.preferredWidth: pairTxt.implicitWidth + 10
                                radius: 5
                                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                                Text {
                                    id: pairTxt; anchors.centerIn: parent
                                    text: translateModule.languageShort(modelData.sourceLang) + "→" + translateModule.languageShort(modelData.targetLang)
                                    color: theme.accent; font.pixelSize: 9; font.weight: Font.DemiBold
                                    font.family: theme.fontFamily
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 1
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.sourceText
                                    color: theme.textSecondary; font.pixelSize: 10
                                    font.family: theme.persianFontFamily
                                    horizontalAlignment: Text.AlignLeft
                                    elide: Text.ElideRight
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.translatedText
                                    color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.Medium
                                    font.family: theme.persianFontFamily
                                    horizontalAlignment: Text.AlignLeft
                                    elide: Text.ElideRight
                                }
                            }

                            Text {
                                visible: !hstRowHover.hovered
                                text: root.dg(modelData.timeText || "")
                                color: theme.textTertiary; font.pixelSize: 9
                                font.family: theme.fontFamily
                            }

                            Rectangle {
                                visible: hstRowHover.hovered
                                Layout.preferredWidth: 22; Layout.preferredHeight: 22; radius: 6
                                color: hcMa.containsMouse ? theme.fillSelected : "transparent"
                                AtollIcon { anchors.centerIn: parent; name: "copy"; width: 11; height: 11; color: theme.textSecondary }
                                MouseArea { id: hcMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: translateModule.copyText(modelData.translatedText) }
                            }

                            Rectangle {
                                visible: hstRowHover.hovered
                                Layout.preferredWidth: 22; Layout.preferredHeight: 22; radius: 6
                                color: hdMa.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.2) : "transparent"
                                AtollIcon { anchors.centerIn: parent; name: "close"; width: 10; height: 10; color: theme.danger }
                                MouseArea { id: hdMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: translateModule.removeHistoryItem(index) }
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            anchors.rightMargin: hstRowHover.hovered ? 56 : 0
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                translateModule.loadHistoryItem(index)
                                root.showHistory = false
                            }
                        }
                    }
                }
            }
        }
    }
}
