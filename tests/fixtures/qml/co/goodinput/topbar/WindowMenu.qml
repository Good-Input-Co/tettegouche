pragma Singleton
import QtQml

// Stands for the desktop's window menu, which the program itself opens.
QtObject {
    property bool namedElsewhere: true
    function open(window, x, y) { return true }
}
