/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// The enums of the exported Swift surface. The raw values of Base are a GUESS (8/10/16 match the digits;
// not probed, P1) and the case order of TokenType is a GUESS (the exported names carry no order, P4).
open class CalculateExpression {
    public enum Base: Int {
        case base8 = 8
        case base10 = 10
        case base16 = 16
    }

    public enum TokenType: Hashable {
        case add, `and`, ans, closeBracket, closeCeil, closeCurlyBrace, closeFloor, closeParenthesis, comma, divide, equal, eulerNumber, exponentiate, factorial, `function`, laTeX, leftRotate, leftShift, literal, multiply, neg, nor, `not`, openBracket, openCeil, openCurlyBrace, openFloor, openParenthesis, `or`, percent, pi, placeholder, punctuation, rightRotate, rightShift, subtract, symbol, texCloseAbs, texCloseCeil, texCloseFloor, texCloseParenthesis, texFrac, texOpenAbs, texOpenCeil, texOpenFloor, texOpenParenthesis, texVerticalBegin, texVerticalEnd, unit, unknown, variable, whitespace, xor
    }
}
