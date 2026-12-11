# frozen_string_literal: true

module RactorHelpers
  # Ruby 4.1 wraps an error that #freeze raises in Ractor::Error, with the
  # original error as its cause.
  def make_shareable_unwrapped(object)
    Ractor.make_shareable(object)
  rescue Ractor::Error => e
    raise e.cause if e.message == "raised calling #freeze" && e.cause

    raise
  end
end
