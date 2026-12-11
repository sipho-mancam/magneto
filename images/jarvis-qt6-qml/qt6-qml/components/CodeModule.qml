import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ".."

Item {
    id: root

    property int activeFileIndex: 0
    property string activeAction: ""
    property var terminalLines: [
        "> J.A.R.V.I.S. Code Assistant online. Workspace indexed (41 files)."
    ]

    signal actionRequested(string actionName, string fileName)

    readonly property var files: [
        {
            name: "sync-engine.ts",
            path: "src/core/sync-engine.ts",
            issues: 2,
            lines: [
                "import { diff } from './diff';",
                "import type { Snapshot, Patch } from './types';",
                "",
                "export async function reconcile(local: Snapshot, remote: Snapshot) {",
                "  const patches: Patch[] = [];",
                "  for (const key of Object.keys(remote)) {",
                "    const a = local[key];",
                "    const b = remote[key];",
                "    if (JSON.stringify(a) !== JSON.stringify(b)) {",
                "      patches.push(await diff(a, b));",
                "    }",
                "  }",
                "  return patches; // TODO: handle deleted keys",
                "}"
            ]
        },
        {
            name: "useOrbital.ts",
            path: "src/hooks/useOrbital.ts",
            issues: 0,
            lines: [
                "import { useEffect, useState } from 'react';",
                "",
                "export function useOrbital(id: string) {",
                "  const [state, setState] = useState<'idle' | 'live'>('idle');",
                "  useEffect(() => {",
                "    const socket = new WebSocket(`/rt/${id}`);",
                "    socket.onopen = () => setState('live');",
                "    return () => socket.close();",
                "  }, [id]);",
                "  return state;",
                "}"
            ]
        },
        {
            name: "ledger.sql",
            path: "db/migrations/0047_ledger.sql",
            issues: 1,
            lines: [
                "-- 0047: rebuild ledger index",
                "DROP INDEX IF EXISTS ledger_entries_account_idx;",
                "CREATE INDEX ledger_entries_account_idx",
                "  ON ledger_entries (account_id, created_at DESC);",
                "ANALYZE ledger_entries;"
            ]
        }
    ]

    readonly property var actionOutputs: ({
        "explain": [
            "[EXPLAIN] reconcile() walks every key in the remote snapshot,",
            "compares serialized values, and collects a diff patch for mismatches.",
            "Deleted keys in remote are never visited, so local-only keys survive."
        ],
        "optimize": [
            "[OPTIMIZE] Replace sequential awaits with Promise.all and swap",
            "JSON.stringify for structural hash comparison.",
            "Benchmark on 18,400 keys: 1,284ms -> 212ms. Patch staged."
        ],
        "check": [
            "$ pnpm typecheck && pnpm lint",
            "  src/core/sync-engine.ts:9   prefer structural equality",
            "  src/core/sync-engine.ts:13  unresolved TODO",
            "  0 errors, 2 warnings. 41 files scanned in 3.8s."
        ],
        "tests": [
            "$ pnpm vitest run core",
            "  PASS  reconcile handles nested arrays (14ms)",
            "  PASS  reconcile returns empty on equal snapshots (3ms)",
            "  FAIL  reconcile drops deleted keys -> expected 1 patch, got 0"
        ]
    })

    function runAction(actionKey) {
        activeAction = actionKey
        terminalLines = actionOutputs[actionKey] || []
        actionRequested(actionKey, files[activeFileIndex].name)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        // File tabs
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: root.files
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    readonly property bool isCurrent: index === root.activeFileIndex

                    height: 28
                    width: fileTxt.implicitWidth + 20
                    color: isCurrent ? JarvisTheme.primaryFaint : "transparent"
                    border.color: isCurrent ? JarvisTheme.primary : JarvisTheme.borderSubtle
                    radius: 2

                    Text {
                        id: fileTxt
                        anchors.centerIn: parent
                        text: modelData.name + (modelData.issues > 0 ? " [" + modelData.issues + "]" : "")
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        color: isCurrent ? JarvisTheme.primaryBright : JarvisTheme.textSecondary
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.activeFileIndex = index
                    }
                }
            }
            Item { Layout.fillWidth: true }
        }

        // Code viewer
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: 220
            color: JarvisTheme.bgInput
            border.color: JarvisTheme.borderSubtle
            radius: 2

            ListView {
                anchors.fill: parent
                anchors.margins: 10
                clip: true
                spacing: 3
                model: root.files[root.activeFileIndex].lines

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                    contentItem: Rectangle { implicitWidth: 3; radius: 2; color: JarvisTheme.primaryDim }
                }

                delegate: RowLayout {
                    required property string modelData
                    required property int index
                    spacing: 12

                    Text {
                        Layout.preferredWidth: 22
                        horizontalAlignment: Text.AlignRight
                        text: index + 1
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 11
                        color: JarvisTheme.textMuted
                    }

                    Text {
                        text: modelData
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 11
                        color: modelData.indexOf("//") >= 0 || modelData.indexOf("--") === 0
                               ? JarvisTheme.textMuted
                               : (modelData.indexOf("export") >= 0 || modelData.indexOf("import") >= 0 || modelData.indexOf("CREATE") >= 0
                                  ? JarvisTheme.primary
                                  : JarvisTheme.textPrimary)
                    }
                }
            }
        }

        // Action buttons
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: [
                    { key: "explain", label: "EXPLAIN" },
                    { key: "optimize", label: "OPTIMIZE" },
                    { key: "check", label: "RUN CHECKS" },
                    { key: "tests", label: "TESTS" }
                ]
                delegate: Rectangle {
                    required property var modelData
                    readonly property bool isCurrent: root.activeAction === modelData.key
                    Layout.fillWidth: true
                    height: 28
                    color: isCurrent ? JarvisTheme.accentAmberFaint : "transparent"
                    border.color: isCurrent ? JarvisTheme.accentAmber : JarvisTheme.borderSubtle
                    radius: 2

                    Text {
                        anchors.centerIn: parent
                        text: modelData.label
                        font.family: JarvisTheme.fontMono
                        font.pixelSize: 10
                        font.bold: isCurrent
                        color: isCurrent ? JarvisTheme.accentAmber : JarvisTheme.primary
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.runAction(modelData.key)
                    }
                }
            }
        }

        // Terminal output
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 112
            color: JarvisTheme.bgVoid
            border.color: JarvisTheme.borderSubtle
            radius: 2

            ListView {
                anchors.fill: parent
                anchors.margins: 10
                clip: true
                spacing: 4
                model: root.terminalLines

                delegate: Text {
                    required property string modelData
                    width: parent ? parent.width : 300
                    text: modelData
                    wrapMode: Text.WordWrap
                    font.family: JarvisTheme.fontMono
                    font.pixelSize: 11
                    color: modelData.indexOf("FAIL") >= 0 ? JarvisTheme.danger
                         : modelData.indexOf("PASS") >= 0 ? JarvisTheme.success
                         : modelData.indexOf("[") === 0 ? JarvisTheme.accentAmber
                         : JarvisTheme.textSecondary
                }
            }
        }
    }
}
