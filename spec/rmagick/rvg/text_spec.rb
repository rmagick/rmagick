# frozen_string_literal: true

describe Magick::RVG, '#text' do
  # The quoted operand of every `text` primitive in the MVG the canvas builds.
  def text_tokens(text, **styles)
    rvg = described_class.new(300, 60) do |canvas|
      element = canvas.text(10, 30, text)
      element.styles(**styles) unless styles.empty?
    end
    text_primitives(rvg).map { |line| line.chomp.split(' ', 3).last }
  end

  def text_primitives(rvg)
    gc = Magick::RVG::Utility::GraphicContext.new
    rvg.add_outermost_primitives(gc)
    gc.inspect.lines.grep(/\Atext /)
  end

  def last_position(rvg)
    text_primitives(rvg).last.split[1]
  end

  # The same operand, quoted by Magick::Draw#text alone.
  def draw_token(text)
    draw = Magick::Draw.new
    draw.text(10, 30, text)
    draw.inspect.split(' ', 3).last
  end

  # Regression: TextStrategy#enquote wrapped the text in quotes before handing it
  # to Magick::Draw#text, which quotes it itself. Draw#text does not trust a
  # string that merely looks quoted -- it cannot, because that is how text ending
  # in a backslash used to break out of the MVG token -- so the quotes enquote had
  # added were drawn as part of the text.
  it 'quotes the text exactly once' do
    ['plain text', "a'b", 'a"b', "a'b\"c", 'a{b}c', 'C:\\path', 'trailing backslash\\', "a'b\"c\\}"].each do |text|
      expect(text_tokens(text)).to eq([draw_token(text)])
    end
  end

  it 'draws text that has invalid bytes' do
    [{}, { letter_spacing: 1 }, { writing_mode: 'tb' }].each do |styles|
      rvg = described_class.new(40, 40) { |canvas| canvas.text(10, 30, "caf\xE9 b").styles(styles) }

      expect { rvg.draw }.not_to raise_error
    end
  end

  it 'draws the text after empty strings' do
    rvg = described_class.new(300, 60) do |canvas|
      canvas.text(10, 30, '') do |text|
        text.tspan('')
        text.tspan('one')
      end
    end

    expect(text_primitives(rvg)).to eq(["text 10,30 'one'\n"])
  end

  # Regression: Splitting the text into words lost the spaces at the end.
  it 'counts the spaces at the end of the text' do
    texts = ['a ', 'a  ', ' ']
    [{ letter_spacing: 1 }, { word_spacing: 3 }, { writing_mode: 'tb' }, { glyph_orientation_horizontal: 90 }].each do |styles|
      texts.each do |text|
        one_text = described_class.new(300, 60) { |canvas| canvas.text(10, 30, "#{text}a").styles(styles) }
        two_texts = described_class.new(300, 60) { |canvas| canvas.text(10, 30, text).styles(styles).tspan('a') }

        expect(last_position(two_texts)).to eq(last_position(one_text))
      end
    end
  end

  it 'splits the text at WORD_SEP' do
    [
      [/ /, 'a b', %w[a b]],
      [/ /, 'a  ', ['a', '', '']],
      [/ +/, 'a  ', ['a', '']],
      [//, 'ab', %w[a b]],
      [//, 'a ', ['a', ' ']],
      [/(\b)/, 'ab', ['ab']],
      [/(?<=\d)/, '12', %w[1 2]],
      [/ */, 'a ', ['a', '']],
      [/ /, "\xE9 b ", ["\xE9", 'b', '']],
      [//, "\u3042b\xE9", ["\u3042", "b\xE9"]],
      [/\W/, "caf\xE9 b", ["caf\xE9", 'b']]
    ].each do |separator, text, words|
      stub_const('Magick::RVG::WORD_SEP', separator)
      strategy = Magick::RVG::Utility::LRTextStrategy.new(Magick::RVG::Utility::GraphicContext.new)

      expect(strategy.split_words(text)).to eq(words)
    end
  end

  it 'quotes vertical text exactly once' do
    expect(text_tokens("x\\", writing_mode: 'tb')).to eq([draw_token('x'), draw_token("\\")])
  end

  # Regression: Each drawing started where the previous one had ended.
  it 'draws the text in the same place each time' do
    rvg = described_class.new(300, 60) do |canvas|
      canvas.text(10, 30, 'one') do |text|
        text.tspan('two').d(0, 5)
        text.tspan('three')
      end
    end

    first = text_primitives(rvg)
    one, two, three = first.map { |line| line.split[1].split(',').map { |value| Float(value) } }

    expect(one).to eq([10, 30])
    expect(two).to match([a_value > one[0], 35])
    expect(three).to match([a_value > two[0], 35])
    expect(text_primitives(rvg)).to eq(first)
  end

  it 'draws the text of a pattern in the same place for each shape' do
    pattern = Magick::RVG::Pattern.new(40, 40) { |canvas| canvas.text(2, 30, 'one') }
    rvg = described_class.new(100, 50) do |canvas|
      canvas.rect(40, 40).styles(fill: pattern)
      canvas.rect(40, 40, 50, 0).styles(fill: pattern)
    end

    first, second = text_primitives(rvg)

    expect(first).to start_with('text 2,30 ')
    expect(second).to eq(first)
  end
end
