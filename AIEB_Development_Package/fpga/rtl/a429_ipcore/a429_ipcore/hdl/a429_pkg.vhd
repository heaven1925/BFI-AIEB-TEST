library ieee;
use ieee.std_logic_1164.all;

package a429_pkg is

    -- '1' when the word has odd parity (valid A429 word)
    function odd_parity(w : std_logic_vector) return std_logic;

end package a429_pkg;

package body a429_pkg is

    function odd_parity(w : std_logic_vector) return std_logic is
        variable p : std_logic := '0';
    begin
        for i in w'range loop
            p := p xor w(i);
        end loop;
        return p;
    end function;

end package body a429_pkg;
